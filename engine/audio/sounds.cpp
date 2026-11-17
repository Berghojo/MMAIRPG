#include "engine/audio/sounds.hpp"

#include <algorithm>
#include <atomic>
#include <thread>
#include <cmath>
#include <vector>

#include "engine/core/rng.hpp"

namespace mm {

namespace {
constexpr float SR = float(Mixer::RATE);
constexpr float TAU = 2 * PI;

/** State-variable filter (Chamberlin, 2x oversampled for stability at high cutoffs). */
struct Svf {
    float low = 0, band = 0;
    // returns band-pass; `lowOut` gets the low-pass
    float step(float x, float cutoff, float q, float* lowOut = nullptr) {
        const float f = 2 * std::sin(PI * std::min(cutoff, SR * 0.2f) / (2 * SR));
        const float damp = 1.0f / std::max(q, 0.5f);
        for (int k = 0; k < 2; ++k) {
            low += f * band;
            const float high = x - low - damp * band;
            band += f * high;
        }
        if (lowOut) *lowOut = low;
        return band;
    }
};

/** Two-pole resonator (one mode of a modal model), excited by its input. */
struct Mode {
    float a1 = 0, a2 = 0, y1 = 0, y2 = 0, amp = 1;
    Mode(float freq, float decaySec, float amplitude) : amp(amplitude) {
        const float r = std::exp(-1.0f / (decaySec * SR));
        a1 = 2 * r * std::cos(TAU * freq / SR);
        a2 = -r * r;
    }
    float step(float x) {
        const float y = a1 * y1 + a2 * y2 + x;
        y2 = y1;
        y1 = y;
        return y * amp;
    }
};

struct Gen {
    Rng rng;
    std::vector<float> out;
    explicit Gen(uint32_t seed, float seconds) : rng(seed), out(size_t(seconds * SR), 0.0f) {}
    float noise() { return float(rng.next()) * 2 - 1; }
    float rnd(float lo, float hi) { return float(rng.range(lo, hi)); }
    size_t n() const { return out.size(); }
    static float t(size_t i) { return float(i) / SR; }
};

float expEnv(float t, float attack, float decay) {
    if (t < attack) return t / attack;
    return std::exp(-(t - attack) / decay);
}

/** Removes DC, trims the inaudible tail (below -50 dB of the peak: memory), fades it, normalises to `peak`. */
void finish(std::vector<float>& x, float peak) {
    float hp = 0, prev = 0;
    const float k = 1.0f - TAU * 25.0f / SR;  // 25 Hz high-pass
    float m0 = 0;
    for (float& s : x) {
        hp = k * (hp + s - prev);
        prev = s;
        s = hp;
        m0 = std::max(m0, std::abs(s));
    }
    size_t last = 0;
    for (size_t i = 0; i < x.size(); ++i)
        if (std::abs(x[i]) > m0 * 0.003f) last = i;
    x.resize(std::clamp(last + size_t(0.02f * SR), std::min(x.size(), size_t(0.05f * SR)), x.size()));
    const size_t fade = std::min<size_t>(x.size(), size_t(0.01f * SR));
    for (size_t i = 0; i < fade; ++i) x[x.size() - 1 - i] *= float(i) / float(fade);
    float m = 0;
    for (float s : x) m = std::max(m, std::abs(s));
    if (m > 1e-9f)
        for (float& s : x) s *= peak / m;
}

/** Band-passed noise whose centre sweeps up then down under a bell envelope: a blade through air. */
void whoosh(Gen& g, float dur, float fLo, float fHi, float q, float gain, float start = 0) {
    Svf f;
    const size_t s0 = size_t(start * SR), len = std::min(g.n() - s0, size_t(dur * SR));
    for (size_t i = 0; i < len; ++i) {
        const float u = float(i) / float(len);
        const float bell = std::pow(std::sin(PI * std::pow(u, 0.7f)), 2.0f);
        const float fc = fLo + (fHi - fLo) * std::sin(PI * u);
        g.out[s0 + i] += f.step(g.noise(), fc, q) * bell * gain;
    }
}

/** Low thump: a sine that drops in pitch. */
void thump(Gen& g, float f0, float f1, float decay, float gain, float start = 0) {
    float ph = 0;
    for (size_t i = size_t(start * SR); i < g.n(); ++i) {
        const float t = Gen::t(i) - start;
        const float f = f1 + (f0 - f1) * std::exp(-t / 0.03f);
        ph += TAU * f / SR;
        g.out[i] += std::sin(ph) * expEnv(t, 0.002f, decay) * gain;
    }
}

/** Filtered noise burst. */
void burst(Gen& g, float fc, float q, float decay, float gain, float start = 0, bool lowpass = false) {
    Svf f;
    for (size_t i = size_t(start * SR); i < g.n(); ++i) {
        const float t = Gen::t(i) - start;
        const float e = expEnv(t, 0.0008f, decay);
        if (e < 1e-4f && t > 0.01f) break;
        float low;
        const float band = f.step(g.noise(), fc, q, &low);
        g.out[i] += (lowpass ? low : band) * e * gain;
    }
}

/** Struck metal: inharmonic modes excited by a short noise click. */
void modal(Gen& g, float f0, const std::vector<float>& ratios, float decay, float gain, float start = 0, float bright = 1) {
    std::vector<Mode> modes;
    for (size_t k = 0; k < ratios.size(); ++k)
        modes.emplace_back(f0 * ratios[k] * g.rnd(0.985f, 1.015f), decay * std::pow(0.75f, float(k)) * g.rnd(0.8f, 1.2f),
                           g.rnd(0.5f, 1.0f) * std::pow(bright, float(k)) / float(k + 1));
    const size_t exc = size_t(0.002f * SR);
    for (size_t i = size_t(start * SR), j = 0; i < g.n(); ++i, ++j) {
        const float x = j < exc ? g.noise() * (1.0f - float(j) / float(exc)) : 0.0f;
        float s = 0;
        for (Mode& m : modes) s += m.step(x);
        g.out[i] += s * gain * 0.05f;
    }
}

const std::vector<float> PLATE{1.0f, 2.76f, 5.40f, 8.93f, 13.34f};          // free plate / blade
const std::vector<float> BOX{1.0f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f, 3.6f};  // hollow chassis


const std::vector<float> GONG{1.0f, 1.52f, 2.0f, 2.36f, 2.74f, 3.2f, 4.15f};  // hammered brass gong
const std::vector<float> BELL{1.0f, 2.0f, 2.99f, 4.07f, 5.2f};               // small brass bell / chime

/** Sample index of `sec` clamped into the buffer. */
size_t at(const Gen& g, float sec) { return std::min(g.n(), size_t(std::max(0.0f, sec) * SR)); }

/** Struck modes with a soft mallet: a raised-cosine pulse of `exciteSec` instead of a noise click
 * (rounder attack, the high modes are barely excited): bells, gongs, chimes. */
void mallet(Gen& g, float f0, const std::vector<float>& ratios, float decay, float gain, float start, float bright,
            float exciteSec = 0.004f) {
    std::vector<Mode> modes;
    for (size_t k = 0; k < ratios.size(); ++k)
        modes.emplace_back(f0 * ratios[k] * g.rnd(0.995f, 1.005f), decay * std::pow(0.8f, float(k)) * g.rnd(0.9f, 1.1f),
                           g.rnd(0.7f, 1.0f) * std::pow(bright, float(k)));
    const size_t exc = std::max<size_t>(1, size_t(exciteSec * SR)), s0 = at(g, start);
    std::vector<float> y(g.n() - s0, 0.0f);  // resonator gain depends on pitch: normalise the layer itself
    for (size_t j = 0; j < y.size(); ++j) {
        const float x = j < exc ? 0.5f - 0.5f * std::cos(TAU * float(j) / float(exc)) : 0.0f;
        for (Mode& m : modes) y[j] += m.step(x);
    }
    float peak = 1e-9f;
    for (float v : y) peak = std::max(peak, std::abs(v));
    for (size_t j = 0; j < y.size(); ++j) g.out[s0 + j] += y[j] * gain / peak;
}

/** Steam: band-passed noise with attack / hold / exponential decay whose centre glides from fc0 to fc1. */
void hiss(Gen& g, float start, float attack, float hold, float decay, float fc0, float fc1, float q, float gain, float sweep = 3.0f) {
    Svf f;
    for (size_t i = at(g, start); i < g.n(); ++i) {
        const float t = Gen::t(i) - start;
        const float e = t < attack ? t / attack : t < attack + hold ? 1.0f : std::exp(-(t - attack - hold) / decay);
        if (t > attack + hold && e < 1e-4f) break;
        const float fc = fc1 + (fc0 - fc1) * std::exp(-t * sweep);
        g.out[i] += f.step(g.noise(), fc, q) * e * gain;
    }
}

/** A small mechanical tick (ratchet pawl, latch): a ringing, very short band-passed click. */
void tick(Gen& g, float start, float fc, float gain, float q = 6.0f) { burst(g, fc, q, 0.003f, gain, start); }

/** Brass horn / steam whistle: harmonics (1/n, damped by `bright`^n) through a low-pass that opens with
 * the envelope, a pitch scoop of `glide` at the start, slight vibrato and breath noise. */
void horn(Gen& g, float start, float dur, float f0, float glide, float bright, float gain, float breath = 0.15f) {
    Svf lpf, br;
    float ph = 0;
    const size_t s0 = at(g, start), s1 = at(g, start + dur + 0.3f);
    for (size_t i = s0; i < s1; ++i) {
        const float t = Gen::t(i) - start;
        const float env = t < 0.09f ? t / 0.09f : t < dur ? 1.0f : std::exp(-(t - dur) / 0.08f);
        const float f = f0 * (1 - glide * std::exp(-t / 0.07f)) * (1 + 0.006f * std::sin(TAU * 5.3f * t));
        ph += TAU * f / SR;
        if (ph > TAU) ph -= TAU;
        float x = 0, a = 1;
        for (int n = 1; n <= 9; ++n, a *= bright) x += std::sin(ph * float(n)) * a / float(n);
        float low;
        lpf.step(x, f0 * (1.5f + 7.0f * env * bright), 0.7f, &low);
        const float b = br.step(g.noise(), f * 2.0f, 2.0f) * breath;
        g.out[i] += (low + b) * env * gain;
    }
}

/** Steam whistle: a near-sine gliding from f0 to f1 over `dur`, with breathy noise around it. */
void whistle(Gen& g, float start, float dur, float f0, float f1, float gain) {
    Svf br;
    float ph = 0;
    const size_t s0 = at(g, start), s1 = at(g, start + dur + 0.15f);
    for (size_t i = s0; i < s1; ++i) {
        const float t = Gen::t(i) - start;
        const float u = std::min(t / dur, 1.0f);
        const float env = (t < 0.08f ? t / 0.08f : 1.0f) * (t < dur ? 0.55f + 0.45f * u : std::exp(-(t - dur) / 0.04f));
        const float f = f0 + (f1 - f0) * u * u * (1 + 0.004f * std::sin(TAU * 6.0f * t));
        ph += TAU * f / SR;
        if (ph > TAU) ph -= TAU;
        const float tone = std::sin(ph) + 0.12f * std::sin(2 * ph);
        g.out[i] += (tone * 0.8f + br.step(g.noise(), f, 3.0f) * 0.6f) * env * gain;
    }
}

/** A blast: falling low thump, low-passed noise roar, crack, metal debris and a steam tail. */
void explosion(Gen& g, float size) {
    thump(g, 95, 30, 0.35f * size, 1.0f);
    burst(g, 500, 0.7f, 0.45f * size, 1.4f, 0.0f, true);
    burst(g, 2600, 0.8f, 0.07f, 0.9f);
    for (int k = 0; k < 10; ++k)
        modal(g, g.rnd(1400, 3200), PLATE, 0.05f, 0.18f, g.rnd(0.15f, 1.1f), 0.7f);
    hiss(g, 0.08f, 0.05f, 0.1f, 0.5f * size, 3200, 900, 0.7f, 0.35f, 2.0f);
}

/** One-pole low-pass over the whole buffer (distant sounds). */
void dull(std::vector<float>& x, float fc) {
    const float k = 1.0f - std::exp(-TAU * fc / SR);
    float y = 0;
    for (float& s : x) s = y += (s - y) * k;
}

/** Folds everything past `len` back onto the start (periodic events become seamless) and truncates. */
void fold(std::vector<float>& x, size_t len) {
    for (size_t i = len; i < x.size(); ++i) x[i % len] += x[i];
    x.resize(len);
}

/** Turns a buffer of len + xfade samples into a seamless loop of `len`: the first `xfade` samples are
 * cross-faded (equal power, for uncorrelated noise) with the overhang, so pcm[len-1] -> pcm[0] is the
 * original pcm[len-1] -> pcm[len] step. */
void loopify(std::vector<float>& x, size_t len) {
    const size_t xf = x.size() - len;
    for (size_t i = 0; i < xf; ++i) {
        const float u = (float(i) + 0.5f) / float(xf);
        x[i] = x[i] * std::sin(0.5f * PI * u) + x[len + i] * std::cos(0.5f * PI * u);
    }
    x.resize(len);
}

/** Scales to the RMS `rms` (loops: loudness, not peak, decides how loud a bed sits), peak capped at 0.95. */
void normaliseRms(std::vector<float>& x, float rms) {
    double e = 0;
    float m = 1e-9f;
    for (float v : x) e += double(v) * double(v), m = std::max(m, std::abs(v));
    if (e <= 0) return;
    const float k = std::min(rms / float(std::sqrt(e / double(x.size()))), 0.95f / m);
    for (float& v : x) v *= k;
}

void normalise(std::vector<float>& x, float peak) {
    float m = 0;
    for (float s : x) m = std::max(m, std::abs(s));
    if (m > 1e-9f)
        for (float& s : x) s *= peak / m;
}

/** DC high-pass over the raw buffer (before loopify, so the seam is not disturbed). */
void dcBlock(std::vector<float>& x) {
    float hp = 0, prev = 0;
    const float k = 1.0f - TAU * 25.0f / SR;
    for (float& s : x) {
        hp = k * (hp + s - prev);
        prev = s;
        s = hp;
    }
}

/** Seconds of overhang that loopify() cross-fades into the start of an ambience bed. */
constexpr float LOOP_XFADE = 0.6f;

/** Adds `layer` to `dst` scaled to the RMS `rms` (layers of very different filters mix predictably). */
void addLayer(std::vector<float>& dst, const std::vector<float>& layer, float rms) {
    double e = 0;
    for (float x : layer) e += double(x) * double(x);
    const float k = e > 0 ? rms / float(std::sqrt(e / double(layer.size()))) : 0.0f;
    for (size_t i = 0; i < std::min(dst.size(), layer.size()); ++i) dst[i] += layer[i] * k;
}

/** Filtered noise layer of n samples: `fn(svf, noise, t)` returns one sample. */
template <class F>
std::vector<float> noiseLayer(Gen& g, size_t n, F fn) {
    std::vector<float> y(n);
    Svf f;
    for (size_t i = 0; i < n; ++i) y[i] = fn(f, g.noise(), Gen::t(i));
    return y;
}

/** Periodic stroke envelope: `strokes` sharp onsets per `period` seconds, each decaying with `k`. */
float strokeEnv(float t, float period, int strokes, float k) {
    const float ph = t * float(strokes) / period;
    return std::exp(-(ph - std::floor(ph)) * k);
}

/** The seamless ambience loops: noise layers over len + xfade, cross-faded into `len`, plus strictly
 * periodic tonal layers (whole cycles per loop) added afterwards. */
std::vector<float> ambienceLoop(Sfx s, Gen& g, float v) {
    const float L = s == Sfx::LoopVent ? 2.0f : s == Sfx::GrenadeFuse ? 1.0f : s == Sfx::LoopWorld ? 10.0f : 6.0f;
    const size_t len = size_t(L * SR), n = size_t((L + (s == Sfx::LoopVent ? 0.3f : LOOP_XFADE)) * SR);
    std::vector<float> x(n, 0.0f), tonal(len, 0.0f);
    const float P = TAU / L;  // one cycle per loop
    const float ph = g.rnd(0, TAU);
    switch (s) {
        case Sfx::LoopWorld: {  // a soft broadband wind over the moor, slow gusts, a far-off low city rumble
            // gusts: one slow swell per 10 s loop, shallow (+-2.5 dB), no pitched component
            auto gust = [&](float t) { return 0.78f + 0.22f * std::sin(P * t + ph) * (0.7f + 0.3f * std::sin(2 * P * t + 1.0f)); };
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {  // the body of the wind: low roar
                         float low;
                         f.step(w, 220 + 40 * std::sin(P * t + ph), 0.6f, &low);
                         return low * gust(t);
                     }), 0.07f);
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {  // the hush in grass and stones: wide band
                         return f.step(w, 650 + 120 * std::sin(P * t + ph + 0.8f), 0.45f) * gust(t) * gust(t);
                     }), 0.03f);
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float) {  // the city far off: rumble under everything
                         float low;
                         f.step(w, 70, 0.6f, &low);
                         return low;
                     }), 0.04f);
            dcBlock(x);
            loopify(x, len);
            break;
        }
        case Sfx::LoopCity: {  // pump-house thrum in strokes, steam hissing somewhere, iron-wheel rumble
            const int strokes = 10;  // ~1.7 Hz, whole strokes per loop
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {
                         return f.step(w, 2600, 0.8f) * (0.55f + 0.45f * std::sin(2 * P * t + ph));
                     }), 0.035f);
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {
                         return f.step(w, 320, 3.0f) * (0.3f + strokeEnv(t, L, strokes, 5.0f));
                     }), 0.05f);
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float) {
                         float low;
                         f.step(w, 120, 0.7f, &low);
                         return low;
                     }), 0.08f);
            for (size_t i = 0; i < len; ++i) {
                const float t = Gen::t(i);
                const float e = 0.45f + 0.55f * strokeEnv(t, L, strokes, 3.5f);
                float th = 0;
                for (int k = 1; k <= 5; ++k) th += std::sin(TAU * 47.0f * float(k) * t + float(k)) / float(k);  // 47 Hz: 282 cycles
                tonal[i] = th * e + 0.05f * std::sin(TAU * 438.5f * t) * (0.5f + 0.5f * std::sin(3 * P * t));  // gear whine
            }
            dcBlock(x);
            loopify(x, len);
            addLayer(x, tonal, 0.06f);
            break;
        }
        case Sfx::LoopUndercity: {  // deep rumble, resonating pipes, trickling water
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {
                         float low;
                         f.step(w, 70, 0.7f, &low);
                         return low * (0.8f + 0.2f * std::sin(P * t + ph));
                     }), 0.12f);
            {
                Mode a(110.0f * (1 + 0.02f * v), 1.4f, 1), b(164.5f, 1.1f, 0.7f), c(233.0f, 0.7f, 0.4f);
                addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {
                             float low;
                             f.step(w, 300, 0.7f, &low);
                             const float y = a.step(low) + b.step(low) + c.step(low);
                             return y * (0.6f + 0.4f * std::sin(2 * P * t + ph));
                         }), 0.03f);
            }
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {
                         return f.step(w, 1700, 2.5f) * std::pow(0.5f + 0.5f * std::sin(3 * P * t + ph * 2), 2.0f);
                     }), 0.012f);
            for (size_t i = 0; i < len; ++i) {
                const float t = Gen::t(i);
                tonal[i] = std::sin(TAU * 40.0f * t) + 0.5f * std::sin(TAU * 80.0f * t + 0.7f);  // 240 cycles per loop
            }
            dcBlock(x);
            loopify(x, len);
            addLayer(x, tonal, 0.03f);
            break;
        }
        case Sfx::LoopVent: {  // a leaking valve: broad hiss with a fast flutter
            auto flutter = [&](float t) { return 1 + 0.15f * std::sin(TAU * 7.0f * t + ph) + 0.1f * std::sin(P * t); };
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) { return f.step(w, 3200 + 300 * v, 0.6f) * flutter(t); }), 0.2f);
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) { return f.step(w, 1100, 0.8f) * flutter(t); }), 0.08f);
            dcBlock(x);
            loopify(x, len);
            break;
        }
        case Sfx::GrenadeFuse: {  // burning fuse crackle + the bomb's clockwork tick-tock (8 per second)
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float) {
                         const float spark = g.rng.next() < 0.015 ? g.noise() * 6 : 0.0f;
                         return f.step(w * 0.15f + spark, 5200, 1.2f);
                     }), 0.05f);
            dcBlock(x);
            loopify(x, len);
            Gen ticks(g.rng.nextU32(), L + 0.05f);
            for (int k = 0; k < 8; ++k) tick(ticks, float(k) / 8.0f, k % 2 ? 2700.0f : 3300.0f, k % 2 ? 0.5f : 0.7f, 7.0f);
            fold(ticks.out, len);
            for (size_t i = 0; i < len; ++i) x[i] += ticks.out[i];
            break;
        }
        default: break;
    }
    return x;
}

void step(Gen& g, float click, float clickQ, float body, float grit, float gritFc) {
    burst(g, click, clickQ, 0.012f, 0.6f);
    thump(g, body * 1.6f, body, 0.035f, 0.5f);
    burst(g, gritFc, 1.2f, 0.05f, grit, 0.008f);
}
}  // namespace

const char* sfxName(Sfx s) {
    static const char* names[] = {"swing1", "swing2", "swing3", "hit_flesh", "hit_metal", "hit_automaton", "kill",
                                  "dodge", "land", "step_cobble", "step_grass", "step_grate", "step_automaton",
                                  "skill_taunt", "skill_guard", "skill_charge", "skill_vent", "skill_heal", "skill_heal_area",
                                  "skill_shot", "skill_leap", "skill_spin", "skill_bleed", "skill_empower",
                                  "skill_grenade_throw", "grenade_fuse_loop", "grenade_blast", "skill_backjump",
                                  "heal_tick", "telegraph_warn", "telegraph_boss", "ricochet",
                                  "ui_skill", "ui_denied", "ui_target", "ui_panel_open", "ui_panel_close",
                                  "amb_clank", "amb_drip", "amb_groan", "dodge_automaton",
                                  "loop_world", "loop_city", "loop_undercity", "loop_vent"};
    static_assert(sizeof(names) / sizeof(names[0]) == size_t(Sfx::Count));
    return names[size_t(s)];
}

bool sfxLoops(Sfx s) { return s == Sfx::GrenadeFuse || s >= Sfx::LoopWorld; }

int sfxVariations(Sfx s) {
    if (s == Sfx::LoopVent) return 2;
    if (sfxLoops(s)) return 1;
    if (s < Sfx::SkTaunt || s == Sfx::DodgeAutomaton || s == Sfx::SkShot || s == Sfx::AmbClank || s == Sfx::AmbDrip || s == Sfx::Ricochet || s == Sfx::HealTick)
        return 3;
    return 2;
}

SoundBuffer synthesize(Sfx s, int variation, uint32_t seed) {
    const uint32_t h = hash3(seed, int(s), variation, 0x50d);
    Gen g(h, 0.1f);
    if (sfxLoops(s)) {
        std::vector<float> x = ambienceLoop(s, g, float(variation));
        if (s == Sfx::GrenadeFuse) normalise(x, 0.7f);
        else normaliseRms(x, LOOP_RMS);  // beds and vents: a known loudness, the game sets the level (bedLevel)
        return SoundBuffer::fromFloat(x);
    }
    auto len = [&](float sec) { g.out.assign(size_t(sec * SR), 0.0f); };
    const float v = float(variation);
    float peak = 0.9f;
    switch (s) {
        case Sfx::Swing1:
        case Sfx::Swing2:
        case Sfx::Swing3: {
            const int k = int(s) - int(Sfx::Swing1);
            const float dur = 0.22f + 0.06f * float(k) + 0.02f * v;
            len(dur + 0.05f);
            whoosh(g, dur, 350 - 60 * float(k), 2400 - 300 * float(k) + g.rnd(-200, 200), 2.2f, 1.0f);
            whoosh(g, dur * 0.8f, 900, 4200, 4.0f, 0.25f, dur * 0.1f);  // thin edge whistle
            peak = 0.6f + 0.1f * float(k);
            break;
        }
        case Sfx::HitFlesh:
            len(0.25f);
            thump(g, 140 + 15 * v, 55, 0.06f, 1.0f);
            burst(g, 900 + 250 * v, 1.0f, 0.03f, 0.9f);      // wet slap
            burst(g, 300, 0.7f, 0.05f, 0.6f, 0.004f, true);  // crunch body
            break;
        case Sfx::HitMetal:
            len(0.9f);
            modal(g, g.rnd(620, 820), PLATE, 0.45f, 1.0f, 0, 0.9f);
            burst(g, 4500, 1.5f, 0.006f, 0.8f);
            thump(g, 160, 90, 0.04f, 0.4f);
            break;
        case Sfx::HitAutomaton:
            len(0.7f);
            modal(g, g.rnd(170, 230), BOX, 0.18f, 1.0f, 0, 0.95f);
            thump(g, 120, 60, 0.07f, 0.8f);
            for (int r = 0; r < 3; ++r)  // loose plates rattling after the blow
                modal(g, g.rnd(900, 1600), PLATE, 0.05f, 0.25f, g.rnd(0.03f, 0.12f), 0.7f);
            break;
        case Sfx::Kill: {
            len(0.9f);
            thump(g, 90, 38, 0.25f, 1.0f);
            Svf f;  // steam escaping, falling in pitch
            for (size_t i = 0; i < g.n(); ++i) {
                const float t = Gen::t(i);
                g.out[i] += f.step(g.noise(), 2200 * std::exp(-t * 2.5f) + 300, 1.5f) * expEnv(t, 0.02f, 0.3f) * 0.5f;
            }
            break;
        }
        case Sfx::Dodge:  // quick dash: a sharp burst of air and a short valve puff (no ground contact)
            len(0.2f);
            whoosh(g, 0.13f + 0.015f * v, 450, 2600 + g.rnd(-250, 250), 2.0f, 1.0f);
            hiss(g, 0.0f, 0.004f, 0.02f, 0.045f, 5200, 2600, 0.9f, 0.45f, 8.0f);
            peak = 0.7f;
            break;
        case Sfx::DodgeAutomaton:  // the chassis is shoved by a piston: stiffer, lower hiss with a clack
            len(0.2f);
            whoosh(g, 0.12f + 0.015f * v, 300, 1600, 1.6f, 0.7f);
            hiss(g, 0.0f, 0.002f, 0.04f, 0.05f, 3600, 1700, 0.7f, 0.9f, 6.0f);
            tick(g, 0.0f, 1900 + 150 * v, 0.35f, 4.0f);
            peak = 0.75f;
            break;
        case Sfx::Land:
            len(0.3f);
            thump(g, 120, 50, 0.07f, 1.0f);
            burst(g, 1800, 0.9f, 0.04f, 0.5f, 0.003f);
            break;
        case Sfx::StepCobble:
            len(0.15f);
            step(g, 2600 + 300 * v, 3.0f, 150, 0.25f, 3500);
            peak = 0.5f;
            break;
        case Sfx::StepGrass:
            len(0.2f);
            for (int k = 0; k < 8; ++k) burst(g, g.rnd(3000, 7000), 1.0f, 0.01f, 0.3f, g.rnd(0, 0.06f));
            thump(g, 110, 70, 0.03f, 0.35f);
            peak = 0.4f;
            break;
        case Sfx::StepGrate:
            len(0.35f);
            modal(g, g.rnd(380, 520), PLATE, 0.12f, 0.8f, 0, 0.8f);
            step(g, 3000, 2.0f, 130, 0.1f, 2000);
            peak = 0.5f;
            break;
        case Sfx::StepAutomaton:
            len(0.4f);
            thump(g, 100, 45, 0.08f, 1.0f);
            modal(g, g.rnd(150, 210), BOX, 0.08f, 0.8f, 0.002f, 0.9f);
            peak = 0.6f;
            break;
        // ---- class skills: brass, iron and steam
        case Sfx::SkTaunt: {  // hammered gong with a short steam-horn blast: "over here"
            len(2.0f);
            const float f0 = g.rnd(92, 106);
            mallet(g, f0, GONG, 1.7f, 1.0f, 0, 0.92f, 0.006f);
            mallet(g, f0 * 3.1f, PLATE, 0.25f, 0.3f, 0, 0.8f, 0.002f);  // the hammer's clang on the rim
            thump(g, 130, 70, 0.08f, 0.5f);
            horn(g, 0.06f, 0.55f, f0 * 1.5f, 0.12f, 0.75f, 0.35f);
            peak = 0.85f;
            break;
        }
        case Sfx::SkGuard:  // two plates clamp shut over the arm, a latch, a breath of steam
            len(0.6f);
            modal(g, g.rnd(420, 500), PLATE, 0.18f, 1.0f, 0, 0.85f);
            modal(g, g.rnd(300, 360), PLATE, 0.22f, 0.9f, 0.045f, 0.85f);
            thump(g, 150, 80, 0.04f, 0.6f, 0.045f);
            tick(g, 0.05f, 5000, 0.5f, 3.0f);
            hiss(g, 0.06f, 0.005f, 0.0f, 0.08f, 4000, 3000, 1.0f, 0.2f);
            peak = 0.8f;
            break;
        case Sfx::SkCharge:  // a piston drives you forward: steam jet, thud, rushing air, rattling chain
            len(1.0f);
            hiss(g, 0, 0.01f, 0.15f, 0.25f, 3200, 900, 0.8f, 0.9f);
            thump(g, 70, 40, 0.3f, 1.0f);
            whoosh(g, 0.5f, 200, 900, 1.4f, 0.7f, 0.05f);
            for (int k = 0; k < 8; ++k) tick(g, g.rnd(0.1f, 0.5f), g.rnd(2500, 4500), 0.15f, 5.0f);
            break;
        case Sfx::SkVent:  // the big pressure release: valve clank, a roaring jet that falls, a low rumble
            len(1.7f);
            modal(g, g.rnd(250, 300), BOX, 0.12f, 0.6f);
            hiss(g, 0.02f, 0.015f, 0.25f, 0.55f, 6000, 1400, 0.6f, 1.4f, 2.5f);
            hiss(g, 0.02f, 0.03f, 0.2f, 0.7f, 1200, 500, 0.7f, 0.8f, 2.0f);
            thump(g, 60, 35, 0.5f, 0.9f, 0.02f);
            peak = 0.95f;
            break;
        case Sfx::SkHeal:  // brass chime, a fifth above, and a soft steam sigh
            len(1.4f);
            mallet(g, g.rnd(860, 900), BELL, 1.0f, 0.6f, 0, 0.6f);
            mallet(g, g.rnd(1290, 1350), BELL, 0.8f, 0.35f, 0.09f, 0.55f);
            hiss(g, 0.05f, 0.18f, 0.1f, 0.45f, 1600, 700, 0.8f, 0.35f);
            peak = 0.7f;
            break;
        case Sfx::SkHealArea:  // a valve ratchets open, a long sigh of healing mist, two chimes
            len(1.9f);
            for (int k = 0; k < 3; ++k) tick(g, 0.05f * float(k), 2600 + 300 * float(k), 0.4f);
            thump(g, 140, 90, 0.03f, 0.3f, 0.12f);
            hiss(g, 0.12f, 0.3f, 0.5f, 0.6f, 2200, 900, 0.7f, 0.5f);
            mallet(g, g.rnd(650, 680), BELL, 1.1f, 0.45f, 0.2f, 0.6f);
            mallet(g, g.rnd(980, 1010), BELL, 1.0f, 0.35f, 0.45f, 0.6f);
            peak = 0.7f;
            break;
        case Sfx::SkShot:  // steam-rifle crack, a boom, the valve venting, then the bolt clacks back
            len(0.75f);
            burst(g, 3500 + 300 * v, 0.6f, 0.004f, 1.3f);
            burst(g, 900, 0.7f, 0.03f, 0.9f, 0, true);
            thump(g, 200, 60, 0.06f, 0.8f);
            hiss(g, 0.02f, 0.01f, 0.0f, 0.18f, 5000, 2200, 1.0f, 0.35f);
            modal(g, g.rnd(1700, 1900), PLATE, 0.03f, 0.3f, 0.32f, 0.8f);
            tick(g, 0.38f, 3000, 0.3f, 3.0f);
            peak = 0.95f;
            break;
        case Sfx::SkLeap:  // leg pistons fire: thud and a jet, then air
            len(0.8f);
            thump(g, 90, 45, 0.12f, 0.9f);
            hiss(g, 0, 0.008f, 0.08f, 0.18f, 4500, 1500, 0.7f, 0.9f);
            whoosh(g, 0.45f, 300, 1600, 1.6f, 0.8f, 0.05f);
            break;
        case Sfx::SkSpin: {  // the blade circles twice, a clockwork whirr winds down
            len(0.85f);
            whoosh(g, 0.38f, 300, 2200, 2.0f, 1.0f);
            whoosh(g, 0.4f, 280, 2000, 2.0f, 0.9f, 0.32f);
            float t = 0.02f, dt = 0.025f;
            for (int k = 0; k < 14; ++k, t += dt, dt *= 1.12f) tick(g, t, g.rnd(3000, 4000), 0.12f);
            break;
        }
        case Sfx::SkBleed: {  // a serrated edge: swish, then a grinding scrape and a ring
            len(0.65f);
            whoosh(g, 0.25f, 400, 2600, 2.4f, 0.9f);
            Svf f;
            for (size_t i = at(g, 0.08f); i < at(g, 0.32f); ++i) {
                const float t = Gen::t(i) - 0.08f;
                const float teeth = std::pow(0.5f + 0.5f * std::sin(TAU * 60.0f * t), 4.0f);
                g.out[i] += f.step(g.noise(), 3500 - 5000 * t, 8.0f) * teeth * expEnv(t, 0.01f, 0.08f) * 0.5f;
            }
            modal(g, g.rnd(1100, 1300), PLATE, 0.12f, 0.4f, 0.08f, 0.8f);
            break;
        }
        case Sfx::SkEmpower: {  // a spring is wound (accelerating ratchet), pressure whistles up, a latch snaps
            len(1.3f);
            float t = 0, dt = 0.09f;
            for (int k = 0; k < 10; ++k, t += dt, dt *= 0.86f) tick(g, t, 2000 + 120 * float(k), 0.25f);
            whistle(g, 0.1f, 0.5f, g.rnd(420, 460), 900, 0.3f);
            tick(g, 0.62f, 4000, 0.6f, 4.0f);
            thump(g, 200, 120, 0.03f, 0.4f, 0.62f);
            hiss(g, 0.64f, 0.005f, 0.02f, 0.2f, 3500, 2000, 1.0f, 0.3f);
            peak = 0.8f;
            break;
        }
        case Sfx::SkGrenadeThrow:  // the pin rings off, the bomb tumbles through the air
            len(0.45f);
            modal(g, g.rnd(1800, 2200), PLATE, 0.1f, 0.5f, 0, 0.8f);
            whoosh(g, 0.3f, 400, 1800, 1.8f, 0.7f, 0.03f);
            peak = 0.6f;
            break;
        case Sfx::GrenadeBlast:
            len(1.9f);
            explosion(g, 1.0f + 0.1f * v);
            peak = 0.95f;
            break;
        case Sfx::SkBackJump:  // a jet of steam pushes you back
            len(0.6f);
            hiss(g, 0, 0.005f, 0.06f, 0.15f, 5000, 1800, 0.7f, 1.0f);
            thump(g, 100, 50, 0.06f, 0.6f);
            whoosh(g, 0.3f, 250, 1200, 1.5f, 0.6f, 0.02f);
            break;
        // ---- combat cues
        case Sfx::HealTick:
            len(0.7f);
            mallet(g, g.rnd(1300, 1450), BELL, 0.5f, 0.5f, 0, 0.5f);
            hiss(g, 0.02f, 0.06f, 0.0f, 0.2f, 1800, 900, 0.8f, 0.1f);
            peak = 0.5f;
            break;
        case Sfx::TelegraphWarn: {  // the enemy builds pressure: whistle rising over a quickening ratchet
            len(1.45f);
            whistle(g, 0, 1.25f, g.rnd(500, 540), 1250, 0.55f);
            float t = 0, dt = 0.16f;
            for (int k = 0; k < 13 && t < 1.25f; ++k, t += dt, dt *= 0.85f) tick(g, t, 2600, 0.35f, 5.0f);
            modal(g, 1600, PLATE, 0.1f, 0.5f, 1.28f, 0.8f);
            peak = 0.85f;
            break;
        }
        case Sfx::TelegraphBoss: {  // a deep two-tone steam horn and a rising hiss: get out
            len(2.8f);
            const float f0 = g.rnd(73, 78);
            horn(g, 0, 2.3f, f0, 0.15f, 0.85f, 1.0f);
            horn(g, 0.3f, 2.0f, f0 * 1.5f, 0.1f, 0.8f, 0.6f);
            hiss(g, 0, 1.8f, 0.45f, 0.2f, 1000, 4000, 0.8f, 0.35f, 0.8f);
            peak = 0.95f;
            break;
        }
        case Sfx::Ricochet: {  // bullet off iron: a ping and a falling whine, some dust
            len(0.4f);
            modal(g, g.rnd(2200, 2700), PLATE, 0.08f, 0.6f, 0, 0.7f);
            burst(g, 1500, 0.8f, 0.03f, 0.6f);
            float ph = 0;
            const float f0 = g.rnd(2800, 3400);
            for (size_t i = 0; i < at(g, 0.25f); ++i) {
                const float t = Gen::t(i);
                ph += TAU * (f0 - 1600 * t / 0.25f) / SR;
                g.out[i] += std::sin(ph) * expEnv(t, 0.005f, 0.07f) * 0.25f;
            }
            peak = 0.7f;
            break;
        }
        // ---- interface: small, dry mechanics
        case Sfx::UiSkill:  // a lever latches
            len(0.09f);
            tick(g, 0, 3200 + 200 * v, 0.6f, 8.0f);
            tick(g, 0.022f, 1800, 0.5f, 6.0f);
            thump(g, 300, 200, 0.01f, 0.2f);
            peak = 0.35f;
            break;
        case Sfx::UiDenied:  // a stuck valve: two dull clunks
            len(0.22f);
            modal(g, 160 + 10 * v, BOX, 0.05f, 1.0f);
            burst(g, 700, 0.8f, 0.02f, 0.4f, 0, true);
            modal(g, 130, BOX, 0.04f, 0.6f, 0.07f);
            peak = 0.4f;
            break;
        case Sfx::UiTarget:  // one fine tick of a dial
            len(0.05f);
            tick(g, 0, 4200 + 300 * v, 0.7f, 10.0f);
            tick(g, 0.012f, 2600, 0.3f, 8.0f);
            peak = 0.25f;
            break;
        case Sfx::UiPanelOpen:  // ratchet up, latch
            len(0.26f);
            for (int k = 0; k < 4; ++k) tick(g, 0.035f * float(k), 2200 + 300 * float(k), 0.5f);
            tick(g, 0.16f, 1500, 0.7f, 4.0f);
            thump(g, 260, 180, 0.012f, 0.3f, 0.16f);
            peak = 0.3f;
            break;
        case Sfx::UiPanelClose:  // latch, ratchet down
            len(0.24f);
            tick(g, 0, 1500, 0.7f, 4.0f);
            thump(g, 240, 160, 0.012f, 0.3f);
            for (int k = 0; k < 3; ++k) tick(g, 0.06f + 0.035f * float(k), 2800 - 300 * float(k), 0.45f);
            peak = 0.3f;
            break;
        // ---- ambience accents
        case Sfx::AmbClank:  // somewhere iron hits iron, muffled by distance
            len(0.9f);
            modal(g, g.rnd(150, 250), BOX, 0.4f, 1.0f, 0, 0.8f);
            modal(g, g.rnd(500, 700), PLATE, 0.3f, 0.4f, g.rnd(0.08f, 0.16f), 0.8f);
            thump(g, 90, 60, 0.05f, 0.5f);
            dull(g.out, 1800);
            peak = 0.7f;
            break;
        case Sfx::AmbDrip: {  // a drop into a puddle: upward-gliding plop and a tiny ring
            len(0.35f);
            float ph = 0;
            const float f0 = g.rnd(600, 800), f1 = g.rnd(1500, 2100);
            for (size_t i = 0; i < g.n(); ++i) {
                const float t = Gen::t(i);
                ph += TAU * (f1 + (f0 - f1) * std::exp(-t / 0.012f)) / SR;
                g.out[i] += std::sin(ph) * expEnv(t, 0.001f, 0.035f);
            }
            mallet(g, f1 * 1.3f, BELL, 0.12f, 0.15f, 0.01f, 0.4f, 0.001f);
            peak = 0.5f;
            break;
        }
        case Sfx::AmbGroan: {  // a pipe under strain: a bent low tone through a moving resonance
            len(2.0f);
            Svf res;
            float ph = 0;
            const float f0 = g.rnd(52, 70), bend = g.rnd(-0.18f, 0.18f);
            for (size_t i = 0; i < g.n(); ++i) {
                const float t = Gen::t(i);
                const float e = t < 0.4f ? t / 0.4f : t < 1.2f ? 1.0f : std::exp(-(t - 1.2f) / 0.35f);
                ph += TAU * f0 * (1 + bend * t / 2.0f + 0.02f * std::sin(TAU * 3.1f * t)) / SR;
                const float saw = 2 * (ph / TAU - std::floor(ph / TAU)) - 1;
                const float rough = 1 + 0.4f * g.noise();
                g.out[i] += res.step(saw * rough, 300 + 250 * t / 2.0f, 6.0f) * e;
            }
            dull(g.out, 1200);
            peak = 0.7f;
            break;
        }
        default: break;
    }
    finish(g.out, peak);
    return SoundBuffer::fromFloat(g.out);
}

SoundBank buildSoundBank(uint32_t seed) {
    SoundBank bank;
    bank.sounds.resize(size_t(Sfx::Count));
    for (int s = 0; s < int(Sfx::Count); ++s) bank.sounds[size_t(s)].resize(size_t(sfxVariations(Sfx(s))));
    // every (sound, variation) is a pure function of the seed: synthesise them on a few threads
    std::atomic<int> next{0};
    auto work = [&] {
        for (int job; (job = next.fetch_add(1)) < int(Sfx::Count) * SFX_VARIATIONS;) {
            const int s = job / SFX_VARIATIONS, v = job % SFX_VARIATIONS;
            if (v < sfxVariations(Sfx(s))) bank.sounds[size_t(s)][size_t(v)] = synthesize(Sfx(s), v, seed);
        }
    };
    const unsigned threads = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
    std::vector<std::thread> pool;
    for (unsigned t = 1; t < threads; ++t) pool.emplace_back(work);
    work();
    for (std::thread& t : pool) t.join();
    return bank;
}

}  // namespace mm
