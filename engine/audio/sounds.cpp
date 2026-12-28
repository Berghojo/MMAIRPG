#include "engine/audio/sounds.hpp"

#include <algorithm>
#include <atomic>
#include <thread>
#include <cmath>
#include <vector>

#include "engine/audio/wav.hpp"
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

/** Sample index of `sec` clamped into the buffer. */
size_t at(const Gen& g, float sec) { return std::min(g.n(), size_t(std::max(0.0f, sec) * SR)); }

/** A blade (or body) through air: no pitched part, only noise. The swing's speed follows a skewed bell;
 * the noise band rises with the speed and its level grows steeply with it (aerodynamic noise), two broad
 * bands (body + edge) with randomised centres. */
void whoosh(Gen& g, float dur, float fLo, float fHi, float q, float gain, float start = 0) {
    Svf body, edge;
    const size_t s0 = at(g, start), len = std::min(g.n() - s0, size_t(dur * SR));
    const float skew = g.rnd(0.45f, 0.75f), qq = std::min(q, 1.2f), edgeK = g.rnd(1.9f, 2.6f), edgeG = g.rnd(0.25f, 0.45f);
    for (size_t i = 0; i < len; ++i) {
        const float u = float(i) / float(len);
        const float speed = std::pow(std::sin(PI * std::pow(u, skew)), 1.5f);
        const float fc = fLo + (fHi - fLo) * speed;
        const float w = g.noise();
        const float y = body.step(w, fc, qq) + edge.step(w, fc * edgeK, qq) * edgeG * speed;
        g.out[s0 + i] += y * speed * speed * gain;
    }
}

/** Two-pole resonator normalised to ~unit gain at its peak (so low and high modes mix predictably). */
struct DampedMode {
    float a1, a2, y1 = 0, y2 = 0, k;
    DampedMode(float freq, float decaySec, float amp) {
        const float r = std::exp(-1.0f / (std::max(decaySec, 0.002f) * SR)), w = TAU * std::min(freq, SR * 0.45f) / SR;
        a1 = 2 * r * std::cos(w);
        a2 = -r * r;
        k = amp * (1 - r) * 2 * std::max(std::sin(w), 0.01f);
    }
    float step(float x) {
        const float y = a1 * y1 + a2 * y2 + x;
        y2 = y1;
        y1 = y;
        return y * k;
    }
};

/** A thud (body, boot, crate): a low-passed noise burst through a heavily damped low resonance. No
 * pitch drop and no sine, so it never "boings". f0: brightness, f1: the damped body resonance. */
void thump(Gen& g, float f0, float f1, float decay, float gain, float start = 0) {
    Svf lp;
    DampedMode m(f1 * g.rnd(0.85f, 1.15f), std::min(decay * 0.4f, 0.025f), 1.0f);
    const float dec = decay * g.rnd(0.75f, 1.2f) * 0.6f, fc = f0 * g.rnd(1.6f, 2.4f);
    for (size_t i = at(g, start); i < g.n(); ++i) {
        const float t = Gen::t(i) - start;
        const float e = expEnv(t, 0.0012f, dec);
        if (t > 0.01f && e < 1e-4f) break;
        float low;
        lp.step(g.noise(), fc, 0.6f, &low);
        g.out[i] += (low * 0.7f + m.step(low) * 1.5f) * e * gain;
    }
}

/** Filtered noise burst. */
void burst(Gen& g, float fc, float q, float decay, float gain, float start = 0, bool lowpass = false) {
    Svf f;
    for (size_t i = at(g, start); i < g.n(); ++i) {
        const float t = Gen::t(i) - start;
        const float e = expEnv(t, 0.0008f, decay);
        if (e < 1e-4f && t > 0.01f) break;
        float low;
        const float band = f.step(g.noise(), fc, q, &low);
        g.out[i] += (lowpass ? low : band) * e * gain;
    }
}

/**
 * A struck solid (metal plate, chassis, gong): many inharmonic modes - the material's first ratios, then
 * random ones further up - each damped the faster the higher it sits, with per-hit jitter of frequency,
 * damping and amplitude, excited by a short noise transient whose length sets how hard the hit is. A
 * broadband click rides on top. The layer is normalised to `gain`.
 */
void modal(Gen& g, float f0, const std::vector<float>& ratios, float decay, float gain, float start = 0, float bright = 1) {
    std::vector<DampedMode> modes;
    float r = 1;
    for (int k = 0; k < 16; ++k) {
        r = size_t(k) < ratios.size() ? ratios[size_t(k)] : r * g.rnd(1.08f, 1.4f);
        const float f = f0 * r * g.rnd(0.97f, 1.03f);
        if (f > 15000) break;
        const float d = decay * std::pow(f0 / f, 0.85f) * g.rnd(0.55f, 1.3f);
        modes.emplace_back(f, d, g.rnd(0.25f, 1.0f) * std::pow(bright, float(k)) / std::sqrt(float(k + 1)));
    }
    const size_t s0 = at(g, start), exc = std::max<size_t>(8, size_t(g.rnd(0.0005f, 0.0022f) * SR));
    std::vector<float> y(g.n() - s0, 0.0f);
    for (size_t j = 0; j < y.size(); ++j) {
        const float x = j < exc ? g.noise() * (1.0f - float(j) / float(exc)) : 0.0f;
        for (DampedMode& m : modes) y[j] += m.step(x);
    }
    float peak = 1e-9f;
    for (float v : y) peak = std::max(peak, std::abs(v));
    for (size_t j = 0; j < y.size(); ++j) g.out[s0 + j] += y[j] * gain / peak;
    burst(g, g.rnd(3500, 7000), 0.5f, g.rnd(0.001f, 0.003f), gain * g.rnd(0.25f, 0.45f), start);  // contact click
}

const std::vector<float> PLATE{1.0f, 2.76f, 5.40f, 8.93f, 13.34f};          // free plate / blade
const std::vector<float> BOX{1.0f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f, 3.6f};  // hollow chassis
const std::vector<float> GONG{1.0f, 1.52f, 2.0f, 2.36f, 2.74f, 3.2f, 4.15f};  // hammered brass gong
const std::vector<float> GLASS{1.0f, 2.32f, 4.25f, 6.63f};                     // a thin glass vial

/** Steam / air: band-passed noise with attack / hold / exponential decay whose centre glides from fc0 to
 * fc1 (a jet's spectrum settling), plus a little low-passed rush under it as real jets have. */
void hiss(Gen& g, float start, float attack, float hold, float decay, float fc0, float fc1, float q, float gain, float sweep = 3.0f) {
    Svf f, lo;
    const float jitter = g.rnd(0.9f, 1.1f);
    for (size_t i = at(g, start); i < g.n(); ++i) {
        const float t = Gen::t(i) - start;
        const float e = t < attack ? t / attack : t < attack + hold ? 1.0f : std::exp(-(t - attack - hold) / decay);
        if (t > attack + hold && e < 1e-4f) break;
        const float fc = (fc1 + (fc0 - fc1) * std::exp(-t * sweep)) * jitter;
        const float w = g.noise();
        float low;
        lo.step(w, fc * 0.25f, 0.6f, &low);
        g.out[i] += (f.step(w, fc, std::min(q, 1.0f)) + low * 0.25f) * e * gain;
    }
}

/** A small mechanical tick (ratchet pawl, latch): a very short band-passed click, randomised per tick. */
void tick(Gen& g, float start, float fc, float gain, float q = 4.0f) {
    burst(g, fc * g.rnd(0.9f, 1.1f), q * g.rnd(0.7f, 1.0f), g.rnd(0.002f, 0.0035f), gain * g.rnd(0.8f, 1.0f), start);
}

/** Steam horn: a few detuned pipes (a reed spectrum through a low-pass that opens with the envelope), slow
 * attack, a tiny pitch settle (no scoop), lots of breath noise. Real horns are pitched; nothing slides. */
void horn(Gen& g, float start, float dur, float f0, float glide, float bright, float gain, float breath = 0.15f) {
    Svf lpf, br;
    float ph[3] = {0, 0, 0};
    const float det[3] = {1.0f, g.rnd(1.003f, 1.007f), g.rnd(0.993f, 0.997f)};
    const size_t s0 = at(g, start), s1 = at(g, start + dur + 0.4f);
    for (size_t i = s0; i < s1; ++i) {
        const float t = Gen::t(i) - start;
        const float env = t < 0.18f ? std::pow(t / 0.18f, 1.5f) : t < dur ? 1.0f : std::exp(-(t - dur) / 0.12f);
        const float f = f0 * (1 - glide * std::exp(-t / 0.1f)) * (1 + 0.002f * g.noise());
        float x = 0;
        for (int p = 0; p < 3; ++p) {
            ph[p] += TAU * f * det[p] / SR;
            if (ph[p] > TAU) ph[p] -= TAU;
            float a = 1;
            for (int n = 1; n <= 9; ++n, a *= bright) x += std::sin(ph[p] * float(n)) * a / float(n);
        }
        float low;
        lpf.step(x * 0.33f, f0 * (1.2f + 6.0f * env * bright), 0.7f, &low);
        const float b = br.step(g.noise(), f * 2.5f, 0.8f) * breath * (0.6f + 0.4f * env);
        g.out[i] += (low + b) * env * gain;
    }
}

/** A blast: low-passed roar with a body thud, a broadband crack, iron debris and a steam tail. */
void explosion(Gen& g, float size) {
    thump(g, 90, 45, 0.35f * size, 1.0f);
    burst(g, 450, 0.6f, 0.5f * size, 1.4f, 0.0f, true);
    burst(g, 2600, 0.5f, 0.06f, 0.9f);
    for (int k = 0; k < 12; ++k) modal(g, g.rnd(900, 3200), PLATE, 0.04f, g.rnd(0.06f, 0.16f), g.rnd(0.15f, 1.2f), 0.7f);
    for (int k = 0; k < 18; ++k) tick(g, g.rnd(0.1f, 1.0f), g.rnd(2000, 6000), g.rnd(0.04f, 0.1f), 2.0f);  // grit
    hiss(g, 0.08f, 0.05f, 0.1f, 0.5f * size, 3000, 1200, 0.6f, 0.3f, 2.0f);
}

/** A thin glass vial knocking against a buckle: few, high, very short modes. */
void glassClink(Gen& g, float start, float gain) {
    modal(g, g.rnd(2400, 3400), GLASS, 0.05f, gain, start, 0.8f);
}

/** Liquid moving in a vial: low band-passed noise with an irregular slosh envelope. */
void slosh(Gen& g, float start, float dur, float gain) {
    Svf f;
    float env = 0, target = 0;
    for (size_t i = at(g, start); i < at(g, start + dur); ++i) {
        const float t = Gen::t(i) - start;
        if (i % 480 == 0) target = g.rnd(0.0f, 1.0f);  // a new wave every 10 ms
        env += (target - env) * 0.002f;
        const float fade = std::min(1.0f, t / 0.03f) * std::min(1.0f, (dur - t) / 0.08f);
        g.out[i] += f.step(g.noise(), g.rnd(500, 900), 1.2f) * env * fade * gain;
    }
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

/** The seamless ambience loops: noise layers (modulations periodic in the loop) over len + xfade,
 * cross-faded into `len`; periodic events (fuse ticks) are folded in afterwards. No sine tones. */
std::vector<float> ambienceLoop(Sfx s, Gen& g, float v) {
    const float L = s == Sfx::LoopVent ? 2.0f : s == Sfx::GrenadeFuse ? 1.0f : s == Sfx::LoopWorld ? 10.0f : 6.0f;
    const size_t len = size_t(L * SR), n = size_t((L + (s == Sfx::LoopVent ? 0.3f : LOOP_XFADE)) * SR);
    std::vector<float> x(n, 0.0f);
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
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {  // the pump's stroke: a low, damped thud
                         float low;
                         f.step(w, 90, 0.8f, &low);
                         return low * (0.35f + strokeEnv(t, L, strokes, 3.5f));
                     }), 0.06f);
            dcBlock(x);
            loopify(x, len);
            break;
        }
        case Sfx::LoopUndercity: {  // deep rumble, resonating pipes, trickling water
            addLayer(x, noiseLayer(g, n, [&](Svf& f, float w, float t) {
                         float low;
                         f.step(w, 70, 0.7f, &low);
                         return low * (0.8f + 0.2f * std::sin(P * t + ph));
                     }), 0.12f);
            {
                DampedMode a(110.0f * (1 + 0.02f * v), 0.25f, 1), b(164.5f, 0.2f, 0.7f), c(233.0f, 0.15f, 0.5f);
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
            dcBlock(x);
            loopify(x, len);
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

enum class Surface { Cobble, Grass, Grate, Iron };

/** One footfall: heel strike (broadband transient + damped body), the toe 40-80 ms later and weaker,
 * then the surface's own grit - stone chips, grass rustle, a damped grate, an iron foot with a servo. */
void footstep(Gen& g, Surface s, float weight) {
    const float toe = g.rnd(0.04f, 0.08f), toeK = g.rnd(0.3f, 0.6f);
    const bool soft = s == Surface::Grass;
    for (int part = 0; part < 2; ++part) {
        const float t0 = part ? toe : 0.0f, k = part ? toeK : 1.0f;
        burst(g, g.rnd(soft ? 1200.0f : 2500.0f, soft ? 2200.0f : 4500.0f), 0.7f, g.rnd(0.0015f, 0.0035f), 0.6f * k * weight, t0);
        thump(g, soft ? 120.0f : 180.0f, g.rnd(70, 110), 0.035f, 0.7f * k * weight, t0);
        switch (s) {
            case Surface::Cobble:  // grit under the sole, a loose chip or two
                burst(g, g.rnd(2800, 4200), 0.8f, g.rnd(0.012f, 0.025f), 0.3f * k, t0 + 0.002f);
                for (int c = 0; c < 2; ++c) tick(g, t0 + g.rnd(0.0f, 0.03f), g.rnd(3000, 6500), 0.12f * k, 2.5f);
                break;
            case Surface::Grass:  // blades brushing: many tiny high bursts spread over the step
                for (int c = 0; c < 9; ++c) burst(g, g.rnd(2500, 7000), 0.7f, g.rnd(0.005f, 0.014f), 0.12f * k, t0 + g.rnd(0.0f, 0.1f));
                break;
            case Surface::Grate:  // the grating flexes: a dull, quickly damped metal ring + rattle
                modal(g, g.rnd(380, 620), PLATE, 0.07f, 0.45f * k, t0, 0.75f);
                tick(g, t0 + g.rnd(0.01f, 0.03f), g.rnd(1500, 2500), 0.15f * k, 2.0f);
                break;
            case Surface::Iron:  // an iron foot: hollow chassis knock, a servo breath on the heel
                modal(g, g.rnd(120, 190), BOX, 0.09f, 0.6f * k, t0, 0.85f);
                if (!part) hiss(g, 0.01f, 0.008f, 0.0f, 0.04f, 3800, 3000, 0.8f, 0.08f);
                break;
        }
    }
}
}  // namespace

const char* sfxName(Sfx s) {
    static const char* names[] = {"swing1", "swing2", "swing3", "hit_flesh", "hit_metal", "hit_automaton", "kill",
                                  "dodge", "land", "step_cobble", "step_grass", "step_grate", "step_automaton",
                                  "skill_guard", "skill_charge", "skill_vent", "skill_heal", "skill_heal_area",
                                  "skill_shot", "skill_leap", "skill_spin", "skill_empower",
                                  "grenade_fuse_loop", "grenade_blast", "skill_backjump",
                                  "heal_tick", "telegraph_warn", "telegraph_boss", "ricochet",
                                  "ui_skill", "ui_denied", "ui_target", "ui_panel_open", "ui_panel_close",
                                  "amb_clank", "amb_drip", "amb_groan", "dodge_automaton",
                                  "swing_sabre", "shield_bash", "swing_staff", "spark_heal", "swing_cleaver",
                                  "cleaver_finisher", "cleaver_second_hit", "rifle_shot", "rifle_vent",
                                  "leg_schuetze_hum", "leg_bollwerk_chime", "leg_feldscher_resonance", "leg_klinge_whisper",
        "hit_blade", "hit_critical", "perfect_dodge", "interrupt", "shield_absorb", "zone_tick",
        "cast_twin_arc", "cast_shadowstep", "cast_phantom_guard", "cast_eclipse_dance", "cast_aether_infusion",
        "cast_beacon", "cast_ward", "cast_drone", "cast_concussive", "cast_barrage", "cast_great_arc",
        "cast_spirit_call", "cast_iron_stance", "cast_cloud_path", "cast_sky_seal",
        "impact_blade", "impact_hammer", "impact_quake", "impact_shield", "impact_aether", "impact_mending",
        "voice_male_effort", "voice_male_shout", "voice_male_pain", "voice_male_death", "voice_female_effort",
        "voice_female_shout", "voice_female_pain", "voice_female_death",
        "foe_ash_attack", "foe_ash_pain", "foe_ash_death", "foe_covenant_attack", "foe_covenant_pain",
        "foe_covenant_death", "foe_chrono_attack", "foe_chrono_pain", "foe_chrono_death", "foe_mire_attack",
        "foe_mire_pain", "foe_mire_death", "foe_rust_attack", "foe_rust_pain", "foe_rust_death", "foe_sky_attack",
        "foe_sky_pain", "foe_sky_death",
        "titan_roar", "titan_step", "titan_break", "quest_done", "level_up",
        "step_wood", "step_dirt", "step_water", "walker_step", "warn_charge", "warn_leap",
        "warn_trap", "warn_blink", "warn_summon", "warn_barrage", "warn_rally", "warn_mend", "foe_slam",
        "foe_blink", "coins", "item_gained", "legendary_found", "chest_open", "quest_started", "event_started",
        "event_failed", "ui_menu_open", "ui_menu_close", "ui_unlock",
        "forge_hammer", "steam_hammer", "shift_whistle", "tower_bell", "electric_arc", "clockwork", "town_cough",
        "gull_call", "crow_call", "dog_bark", "cat_meow", "rat_squeak", "frog_croak", "owl_call",
        "cattle_low", "sheep_bleat", "ship_horn", "ship_creak", "thunder", "toxic_bubbles",
        "blow_gather", "blow_finisher", "blow_ultimate",
        "blade_launch", "spirit_armor", "parry_wave", "storm_cut", "steam_burst", "steam_mark", "steam_mark_burst", "suction",
        "steam_cloud", "fire_ignite", "fire_consume", "fire_overheat", "fire_blast", "magma_open", "rift_tear", "rift_blast",
        "frost_burst", "ice_wall", "ice_ground", "storm_burst", "nature_burst", "shadow_burst",
        "ice_freeze", "ice_shatter", "ice_clone", "ice_swap", "ice_still", "ice_sheathe", "ice_collapse",
        "mine_set", "cast_pump", "buckshot", "hook_throw", "hook_land", "bomb_fall",
        "hit_wood", "hit_plant", "hit_stone", "hit_spirit", "hit_hull", "hit_glass", "hit_earth", "sky_bolt", "pole_clash", "live_rope", "drone_launch", "golem_slam", "buck_return",
        "blood_drain", "blood_burst", "blood_pool", "holy_beam", "holy_ground", "holy_bless", "holy_saved", "tech_arc", "tech_drone", "tech_charge",
        "titan_kneel", "titan_rise", "trial_success", "trial_failure",
        "loop_world", "loop_city", "loop_undercity", "loop_vent", "loop_rain", "loop_murmur",
        "loop_waves", "loop_birds", "loop_crickets"};
    static_assert(sizeof(names) / sizeof(names[0]) == size_t(Sfx::Count));
    return names[size_t(s)];
}

bool sfxLoops(Sfx s) { return s == Sfx::GrenadeFuse || s >= Sfx::LoopWorld; }

namespace {
Sfx standInForFoe(Sfx s) {
    const int kind = (int(s) - int(Sfx::FoeAshAttack)) % 3;
    return kind == 0 ? Sfx::TelegraphWarn : kind == 1 ? Sfx::HitFlesh : Sfx::Kill;
}
int synthesisSeed(Sfx s) {
    constexpr int RECORDED_ONLY = int(Sfx::LoopWorld) - int(Sfx::HitBlade), RETIRED_SOUNDS = 3;
    const int place = s >= Sfx::LoopWorld ? int(s) - RECORDED_ONLY : int(s);
    return s >= Sfx::GrenadeFuse ? place + RETIRED_SOUNDS : place;
}
}  // namespace

Sfx synthesisOf(Sfx s) {
    if (s >= Sfx::FoeAshAttack && s <= Sfx::FoeSkyDeath) return standInForFoe(s);
    switch (s) {
        case Sfx::HitPlant:
        case Sfx::HitEarth:
        case Sfx::HitBlade: return Sfx::HitFlesh;
        case Sfx::HitStone: return Sfx::StepCobble;
        case Sfx::HitWood: return Sfx::HitFlesh;
        case Sfx::HitSpirit:
        case Sfx::HitGlass: return Sfx::Ricochet;
        case Sfx::HitHull: return Sfx::HitAutomaton;
        case Sfx::HitCritical: return Sfx::HitMetal;
        case Sfx::PerfectDodge: return Sfx::SparkHeal;
        case Sfx::Interrupt: return Sfx::ShieldBash;
        case Sfx::ShieldAbsorb: return Sfx::HitMetal;
        case Sfx::ZoneTick: return Sfx::Ricochet;
        case Sfx::CastTwinArc: return Sfx::SkSpin;
        case Sfx::CastShadowstep: return Sfx::SkLeap;
        case Sfx::CastPhantomGuard: return Sfx::SkGuard;
        case Sfx::CastEclipseDance: return Sfx::SkEmpower;
        case Sfx::CastAetherInfusion: return Sfx::SkHeal;
        case Sfx::CastBeacon: return Sfx::SkHealArea;
        case Sfx::CastWard: return Sfx::SkGuard;
        case Sfx::MineSet:
        case Sfx::CastPump:
        case Sfx::HookThrow:
        case Sfx::CastDrone: return Sfx::RifleVent;
        case Sfx::Buckshot: return Sfx::SkShot;
        case Sfx::HookLand: return Sfx::Land;
        case Sfx::BombFall: return Sfx::TelegraphWarn;
        case Sfx::SkyBolt: return Sfx::GrenadeBlast;
        case Sfx::PoleClash: return Sfx::HitMetal;
        case Sfx::LiveRope: return Sfx::Ricochet;
        case Sfx::DroneLaunch: return Sfx::RifleVent;
        case Sfx::GolemSlam: return Sfx::GrenadeBlast;
        case Sfx::BuckReturn: return Sfx::Swing2;
        case Sfx::CastConcussive: return Sfx::SkVent;
        case Sfx::CastBarrage: return Sfx::SkShot;
        case Sfx::CastGreatArc: return Sfx::SkCharge;
        case Sfx::CastSpiritCall: return Sfx::SkVent;
        case Sfx::CastIronStance: return Sfx::SkGuard;
        case Sfx::CastCloudPath: return Sfx::SkLeap;
        case Sfx::CastSkySeal: return Sfx::SkEmpower;
        case Sfx::ImpactBlade: return Sfx::CleaverFinisher;
        case Sfx::ImpactHammer: return Sfx::ShieldBash;
        case Sfx::ImpactQuake: return Sfx::GrenadeBlast;
        case Sfx::ImpactShield: return Sfx::SkGuard;
        case Sfx::ImpactAether: return Sfx::GrenadeBlast;
        case Sfx::ImpactMending: return Sfx::HealTick;
        case Sfx::VoiceMaleEffort:
        case Sfx::VoiceMaleShout:
        case Sfx::VoiceFemaleEffort:
        case Sfx::VoiceFemaleShout: return Sfx::Swing1;
        case Sfx::VoiceMalePain:
        case Sfx::VoiceFemalePain: return Sfx::HitFlesh;
        case Sfx::VoiceMaleDeath:
        case Sfx::VoiceFemaleDeath: return Sfx::Kill;
        case Sfx::TitanRoar:
        case Sfx::TitanRise:
        case Sfx::TrialFailure: return Sfx::TelegraphBoss;
        case Sfx::TitanKneel: return Sfx::GrenadeBlast;
        case Sfx::TrialSuccess: return Sfx::SkEmpower;
        case Sfx::TitanStep:
        case Sfx::BlowUltimate:
        case Sfx::TitanBreak: return Sfx::GrenadeBlast;
        case Sfx::QuestDone:
        case Sfx::LevelUp:
        case Sfx::LegendaryFound: return Sfx::SkEmpower;
        case Sfx::StepWood:
        case Sfx::StepDirt: return Sfx::StepCobble;
        case Sfx::StepWater: return Sfx::StepGrass;
        case Sfx::WalkerStep:
        case Sfx::FoeSlam: return Sfx::GrenadeBlast;
        case Sfx::WarnSummon:
        case Sfx::EventStarted:
        case Sfx::EventFailed: return Sfx::TelegraphBoss;
        case Sfx::WarnCharge:
        case Sfx::WarnLeap:
        case Sfx::WarnTrap:
        case Sfx::WarnBlink:
        case Sfx::WarnBarrage:
        case Sfx::WarnRally:
        case Sfx::WarnMend: return Sfx::TelegraphWarn;
        case Sfx::FoeBlink: return Sfx::SkVent;
        case Sfx::Coins:
        case Sfx::ItemGained: return Sfx::HealTick;
        case Sfx::ChestOpen: return Sfx::SkGuard;
        case Sfx::QuestStarted:
        case Sfx::UiMenuOpen: return Sfx::UiPanelOpen;
        case Sfx::UiMenuClose: return Sfx::UiPanelClose;
        case Sfx::UiUnlock: return Sfx::UiSkill;
        case Sfx::ForgeHammer:
        case Sfx::SteamHammer:
        case Sfx::Clockwork:
        case Sfx::ShipCreak: return Sfx::AmbClank;
        case Sfx::ShiftWhistle:
        case Sfx::ShipHorn:
        case Sfx::TowerBell:
        case Sfx::Thunder: return Sfx::AmbGroan;
        case Sfx::BlowGather: return Sfx::SkEmpower;
        case Sfx::BlowFinisher: return Sfx::CleaverFinisher;
        case Sfx::ElectricArc: return Sfx::HealTick;
        case Sfx::BladeLaunch:
        case Sfx::StormCut: return Sfx::CleaverFinisher;
        case Sfx::SpiritArmor: return Sfx::SkEmpower;
        case Sfx::ParryWave:
        case Sfx::IceStill:
        case Sfx::IceSheathe:
        case Sfx::IceCollapse:
        case Sfx::IceWall: return Sfx::ShieldBash;
        case Sfx::SteamBurst:
        case Sfx::SteamMark:
        case Sfx::Suction:
        case Sfx::SteamCloud:
        case Sfx::FireIgnite:
        case Sfx::FireOverheat:
        case Sfx::MagmaOpen: return Sfx::SkVent;
        case Sfx::SteamMarkBurst:
        case Sfx::FireConsume:
        case Sfx::FireBlast:
        case Sfx::RiftTear:
        case Sfx::RiftBlast:
        case Sfx::FrostBurst:
        case Sfx::StormBurst:
        case Sfx::NatureBurst:
        case Sfx::IceShatter:
        case Sfx::ShadowBurst:
        case Sfx::BloodBurst:
        case Sfx::HolyBeam: return Sfx::GrenadeBlast;
        case Sfx::BloodDrain:
        case Sfx::BloodPool: return Sfx::SkVent;
        case Sfx::HolyGround:
        case Sfx::HolyBless:
        case Sfx::HolySaved:
        case Sfx::TechCharge: return Sfx::SkHeal;
        case Sfx::TechArc:
        case Sfx::TechDrone: return Sfx::Ricochet;
        case Sfx::IceFreeze:
        case Sfx::IceClone:
        case Sfx::IceSwap:
        case Sfx::IceGround: return Sfx::Ricochet;
        case Sfx::TownCough:
        case Sfx::GullCall:
        case Sfx::CrowCall:
        case Sfx::DogBark:
        case Sfx::CatMeow:
        case Sfx::RatSqueak:
        case Sfx::FrogCroak:
        case Sfx::OwlCall:
        case Sfx::CattleLow:
        case Sfx::SheepBleat:
        case Sfx::ToxicBubbles: return Sfx::AmbDrip;
        case Sfx::LoopRain:
        case Sfx::LoopMurmur:
        case Sfx::LoopWaves:
        case Sfx::LoopBirds:
        case Sfx::LoopCrickets: return Sfx::LoopVent;
        default: return s;
    }
}

int sfxVariations(Sfx s) {
    if (synthesisOf(s) != s) return 1;
    if (s == Sfx::LoopVent) return 2;
    if (sfxLoops(s)) return 1;
    if ((s >= Sfx::StepCobble && s <= Sfx::StepAutomaton) || (s >= Sfx::HitFlesh && s <= Sfx::HitAutomaton)) return 5;
    if (s == Sfx::RifleShot) return SFX_VARIATIONS;  // spammed every 0.42 s: many takes so it never machine-guns
    if (s == Sfx::RifleVent || s == Sfx::CleaverFinisher) return 2;
    if (s >= Sfx::SwingSabre && s <= Sfx::CleaverSecondHit) return 4;
    if (s < Sfx::SkGuard || s == Sfx::DodgeAutomaton || s == Sfx::SkShot || s == Sfx::AmbClank || s == Sfx::AmbDrip || s == Sfx::Ricochet || s == Sfx::HealTick)
        return 3;
    return 2;
}

SoundBuffer synthesize(Sfx s, int variation, uint32_t seed) {
    s = synthesisOf(s);
    const uint32_t h = hash3(seed, synthesisSeed(s), variation, 0x50d);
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
        case Sfx::Swing3: {  // the blade through air: noise only, band and level follow the swing speed
            const int k = int(s) - int(Sfx::Swing1);
            const float dur = (0.2f + 0.05f * float(k)) * g.rnd(0.9f, 1.1f);
            len(dur + 0.04f);
            whoosh(g, dur, 250 - 30 * float(k), 1700 - 150 * float(k) + g.rnd(-200, 200), 0.9f, 1.0f);
            peak = 0.55f + 0.08f * float(k);
            break;
        }
        case Sfx::HitFlesh:  // a blade into a padded coat: body thud, wet slap, leather, a little crunch
            len(0.25f);
            thump(g, g.rnd(180, 260), g.rnd(80, 120), 0.06f, 1.0f);
            burst(g, g.rnd(900, 1400), 0.8f, g.rnd(0.012f, 0.02f), 0.7f, 0.001f);
            burst(g, g.rnd(3000, 5000), 0.7f, 0.005f, 0.35f);
            for (int c = 0; c < 3; ++c) tick(g, g.rnd(0.003f, 0.02f), g.rnd(1200, 2500), 0.12f, 2.0f);
            break;
        case Sfx::HitMetal:  // steel on an iron plate: many short inharmonic modes and a hard click
            len(0.6f);
            modal(g, g.rnd(480, 820), PLATE, g.rnd(0.18f, 0.3f), 1.0f, 0, 0.9f);
            thump(g, 300, 140, 0.03f, 0.35f);
            break;
        case Sfx::HitAutomaton:  // a hollow chassis: dull box modes, a thud, loose plates rattling after
            len(0.55f);
            modal(g, g.rnd(150, 230), BOX, g.rnd(0.1f, 0.16f), 1.0f, 0, 0.9f);
            thump(g, 220, 90, 0.06f, 0.7f);
            for (int r = 0; r < 3; ++r) modal(g, g.rnd(900, 1700), PLATE, 0.03f, 0.18f, g.rnd(0.03f, 0.12f), 0.7f);
            break;
        case Sfx::Kill: {  // the last blow lands, a gasp of steam, the body hits the ground
            len(0.9f);
            thump(g, 170, 80, 0.12f, 1.0f);
            hiss(g, 0.01f, 0.02f, 0.05f, 0.25f, 2600, 1500, 0.6f, 0.45f, 2.0f);
            const float fall = g.rnd(0.28f, 0.42f);
            thump(g, 140, 70, 0.08f, 0.6f, fall);
            burst(g, 2200, 0.7f, 0.03f, 0.25f, fall + 0.002f);
            break;
        }
        case Sfx::Dodge:  // quick dash: a sharp burst of air and a short valve puff (no ground contact)
            len(0.2f);
            whoosh(g, 0.13f + 0.015f * v, 400, 2400 + g.rnd(-250, 250), 0.9f, 1.0f);
            hiss(g, 0.0f, 0.004f, 0.02f, 0.045f, 4800, 3000, 0.8f, 0.4f, 8.0f);
            peak = 0.65f;
            break;
        case Sfx::DodgeAutomaton:  // the chassis is shoved by a piston: stiffer, lower hiss with a clack
            len(0.2f);
            whoosh(g, 0.12f + 0.015f * v, 280, 1500, 0.9f, 0.7f);
            hiss(g, 0.0f, 0.002f, 0.04f, 0.05f, 3400, 2000, 0.7f, 0.9f, 6.0f);
            tick(g, 0.0f, 1900, 0.35f, 3.0f);
            peak = 0.7f;
            break;
        case Sfx::Land:  // boots hit the ground: heel thud, scuff, gravel
            len(0.3f);
            thump(g, 200, 85, 0.06f, 1.0f);
            burst(g, 2000, 0.7f, 0.03f, 0.4f, 0.003f);
            for (int c = 0; c < 4; ++c) tick(g, g.rnd(0.005f, 0.06f), g.rnd(2500, 6000), 0.1f, 2.0f);
            break;
        case Sfx::StepCobble:
            len(0.18f);
            footstep(g, Surface::Cobble, 1.0f);
            peak = 0.5f;
            break;
        case Sfx::StepGrass:
            len(0.22f);
            footstep(g, Surface::Grass, 0.8f);
            peak = 0.4f;
            break;
        case Sfx::StepGrate:
            len(0.3f);
            footstep(g, Surface::Grate, 1.0f);
            peak = 0.5f;
            break;
        case Sfx::StepAutomaton:
            len(0.3f);
            footstep(g, Surface::Iron, 1.2f);
            peak = 0.6f;
            break;
        // ---- class skills: brass, iron and steam
        case Sfx::SkGuard:  // two plates clamp shut over the arm, a latch, a breath of steam
            len(0.5f);
            modal(g, g.rnd(420, 520), PLATE, 0.1f, 1.0f, 0, 0.85f);
            modal(g, g.rnd(300, 380), PLATE, 0.12f, 0.9f, g.rnd(0.035f, 0.055f), 0.85f);
            thump(g, 260, 120, 0.03f, 0.5f, 0.045f);
            tick(g, 0.05f, 4500, 0.4f, 3.0f);
            hiss(g, 0.06f, 0.005f, 0.0f, 0.08f, 4000, 3000, 0.8f, 0.2f);
            peak = 0.8f;
            break;
        case Sfx::SkCharge:  // a piston drives you forward: steam jet, thud, rushing air, rattling chain
            len(0.9f);
            hiss(g, 0, 0.01f, 0.15f, 0.25f, 3000, 1200, 0.7f, 0.9f);
            thump(g, 160, 70, 0.12f, 1.0f);
            whoosh(g, 0.5f, 200, 900, 0.9f, 0.7f, 0.05f);
            for (int c = 0; c < 8; ++c) tick(g, g.rnd(0.1f, 0.5f), g.rnd(2500, 4500), 0.15f, 3.0f);
            break;
        case Sfx::SkVent:  // the big pressure release: valve clank, a roaring jet, a low rumble
            len(1.6f);
            modal(g, g.rnd(250, 320), BOX, 0.08f, 0.6f);
            hiss(g, 0.02f, 0.015f, 0.25f, 0.5f, 5000, 2000, 0.6f, 1.4f, 2.0f);
            hiss(g, 0.02f, 0.03f, 0.2f, 0.6f, 1100, 700, 0.6f, 0.8f, 2.0f);
            thump(g, 120, 60, 0.3f, 0.7f, 0.02f);
            peak = 0.95f;
            break;
        case Sfx::SkHeal:  // a vial is uncorked: a soft steam sigh, a faint glass knock, liquid moving
            len(1.0f);
            hiss(g, 0.0f, 0.18f, 0.12f, 0.35f, 1500, 950, 0.6f, 0.6f, 1.0f);
            glassClink(g, g.rnd(0.02f, 0.05f), 0.25f);
            slosh(g, 0.08f, 0.45f, 0.35f);
            peak = 0.6f;
            break;
        case Sfx::SkHealArea:  // a valve ratchets open, a long sigh of healing mist, vials clink
            len(1.7f);
            for (int c = 0; c < 3; ++c) tick(g, 0.05f * float(c), 2400 + 250 * float(c), 0.4f);
            thump(g, 240, 120, 0.03f, 0.3f, 0.12f);
            hiss(g, 0.12f, 0.3f, 0.5f, 0.5f, 1900, 1100, 0.6f, 0.6f, 1.0f);
            glassClink(g, 0.2f, 0.18f);
            glassClink(g, g.rnd(0.3f, 0.45f), 0.12f);
            peak = 0.65f;
            break;
        case Sfx::SkShot:  // steam-rifle crack, a boom, the valve venting, then the bolt clacks back
            len(0.7f);
            burst(g, g.rnd(3000, 4200), 0.5f, g.rnd(0.003f, 0.005f), 1.3f);
            burst(g, g.rnd(700, 1000), 0.6f, 0.035f, 0.9f, 0, true);
            thump(g, 260, 100, 0.06f, 0.7f);
            hiss(g, 0.02f, 0.01f, 0.0f, 0.18f, 4500, 2600, 0.8f, 0.35f);
            modal(g, g.rnd(1600, 2000), PLATE, 0.03f, 0.3f, g.rnd(0.3f, 0.36f), 0.8f);
            tick(g, 0.38f + g.rnd(0.0f, 0.03f), 3000, 0.3f, 2.5f);
            peak = 0.95f;
            break;
        case Sfx::SkLeap:  // leg pistons fire: thud and a jet, then air
            len(0.7f);
            thump(g, 180, 75, 0.1f, 0.9f);
            hiss(g, 0, 0.008f, 0.08f, 0.16f, 4200, 2000, 0.7f, 0.9f);
            whoosh(g, 0.45f, 300, 1500, 0.9f, 0.8f, 0.05f);
            break;
        case Sfx::SkSpin: {  // the blade circles twice, a clockwork whirr winds down
            len(0.85f);
            whoosh(g, 0.38f, 300, 1900, 0.9f, 1.0f);
            whoosh(g, 0.4f, 280, 1800, 0.9f, 0.9f, 0.32f);
            float t = 0.02f, dt = 0.025f;
            for (int c = 0; c < 14; ++c, t += dt, dt *= 1.12f) tick(g, t, g.rnd(3000, 4000), 0.1f);
            break;
        }
        case Sfx::SkEmpower: {  // a spring is wound (accelerating ratchet), pressure builds, a latch snaps
            len(1.0f);
            float t = 0, dt = 0.09f;
            for (int c = 0; c < 10; ++c, t += dt, dt *= 0.86f) tick(g, t, 2200 + 100 * float(c), 0.25f);
            hiss(g, 0.05f, 0.5f, 0.02f, 0.06f, 900, 2400, 0.6f, 0.3f, 2.0f);
            tick(g, 0.6f, 4000, 0.6f, 3.0f);
            thump(g, 300, 140, 0.03f, 0.4f, 0.6f);
            hiss(g, 0.62f, 0.005f, 0.02f, 0.18f, 3400, 2400, 0.8f, 0.3f);
            peak = 0.8f;
            break;
        }
        case Sfx::GrenadeBlast:
            len(1.9f);
            explosion(g, 1.0f + 0.1f * v);
            peak = 0.95f;
            break;
        case Sfx::SkBackJump:  // a jet of steam pushes you back
            len(0.55f);
            hiss(g, 0, 0.005f, 0.06f, 0.14f, 4600, 2200, 0.7f, 1.0f);
            thump(g, 180, 80, 0.06f, 0.6f);
            whoosh(g, 0.3f, 250, 1200, 0.9f, 0.6f, 0.02f);
            break;
        // ---- combat cues
        case Sfx::HealTick:  // on the healed: a short sigh and a faint vial knock
            len(0.45f);
            hiss(g, 0.0f, 0.06f, 0.0f, 0.15f, 1600, 1100, 0.6f, 0.3f);
            glassClink(g, g.rnd(0.0f, 0.03f), 0.2f);
            peak = 0.45f;
            break;
        case Sfx::TelegraphWarn: {  // pressure builds in the enemy's rig: a swelling hiss over a quickening
                                    // ratchet, then a short burst from a real (fixed-pitch) steam whistle
            len(1.4f);
            hiss(g, 0, 1.0f, 0.1f, 0.12f, 700, 2600, 0.6f, 0.6f, 1.2f);
            float t = 0, dt = 0.16f;
            for (int c = 0; c < 13 && t < 1.0f; ++c, t += dt, dt *= 0.85f) tick(g, t, 2400, 0.35f, 3.0f);
            horn(g, 0.95f, 0.3f, g.rnd(880, 960), 0.0f, 0.35f, 0.4f, 0.6f);
            peak = 0.85f;
            break;
        }
        case Sfx::TelegraphBoss: {  // a ship's steam horn (two pipes a third apart) and a rising pressure hiss
            len(2.7f);
            const float f0 = g.rnd(92, 100);
            horn(g, 0, 2.1f, f0, 0.02f, 0.85f, 1.0f, 0.3f);
            horn(g, 0.12f, 1.95f, f0 * 1.26f, 0.02f, 0.8f, 0.6f, 0.3f);
            hiss(g, 0, 1.6f, 0.4f, 0.2f, 1000, 3000, 0.6f, 0.3f, 0.8f);
            peak = 0.95f;
            break;
        }
        case Sfx::Ricochet:  // bullet off iron: a hard click, a short metal ring, chips and dust
            len(0.35f);
            modal(g, g.rnd(1800, 2800), PLATE, 0.05f, 0.6f, 0, 0.75f);
            burst(g, g.rnd(1200, 1800), 0.6f, 0.03f, 0.5f, 0.002f);
            for (int c = 0; c < 5; ++c) tick(g, g.rnd(0.01f, 0.12f), g.rnd(2500, 6500), 0.1f, 2.0f);
            peak = 0.7f;
            break;
        // ---- class basic attacks
        case Sfx::SwingSabre: {  // a thin sabre: fast, high, narrow band; a faint steel shimmer at the fastest point
            const float dur = g.rnd(0.13f, 0.17f);
            len(dur + 0.04f);
            whoosh(g, dur, 600, 3600 + g.rnd(-300, 300), 1.1f, 1.0f);
            whoosh(g, dur * 0.8f, 1800, 6500, 1.2f, 0.25f, dur * 0.1f);  // the edge
            peak = 0.5f;
            break;
        }
        case Sfx::ShieldBash: {  // a riveted iron shield into a body: low plate modes, a heavy thud, rattling rivets
            len(0.55f);
            thump(g, 200, g.rnd(70, 95), 0.1f, 1.0f);
            modal(g, g.rnd(170, 240), BOX, g.rnd(0.08f, 0.13f), 0.75f, 0.002f, 0.85f);
            burst(g, g.rnd(800, 1200), 0.6f, 0.02f, 0.4f, 0.001f);
            for (int r = 0; r < 4; ++r) modal(g, g.rnd(1400, 2600), PLATE, 0.02f, 0.1f, g.rnd(0.02f, 0.09f), 0.6f);
            peak = 0.9f;
            break;
        }
        case Sfx::SwingStaff: {  // a long pole: low, broad, slower air; the lantern's glass and chain rattle after
            const float dur = g.rnd(0.3f, 0.38f);
            len(dur + 0.35f);
            whoosh(g, dur, 160, 1000 + g.rnd(-120, 120), 0.8f, 1.0f);
            const float swing = dur * g.rnd(0.45f, 0.6f);
            for (int c = 0; c < 6; ++c) tick(g, swing + g.rnd(0.0f, 0.22f), g.rnd(2600, 4800), g.rnd(0.06f, 0.14f), 2.5f);  // chain links
            glassClink(g, swing + g.rnd(0.02f, 0.08f), 0.12f);  // the lantern's glass in its brass cage
            modal(g, g.rnd(900, 1300), PLATE, 0.03f, 0.08f, swing + g.rnd(0.05f, 0.15f), 0.6f);  // cage knock
            peak = 0.55f;
            break;
        }
        case Sfx::SparkHeal: {  // embers settling on the ally: a soft, sparse crackle under a faint warm hiss
            len(0.7f);
            hiss(g, 0.0f, 0.08f, 0.1f, 0.2f, 1800, 1300, 0.6f, 0.15f, 1.0f);
            float t = g.rnd(0.0f, 0.02f);
            for (int c = 0; c < 22 && t < 0.55f; ++c, t += g.rnd(0.008f, 0.05f) * (1.0f + 2.0f * t))
                burst(g, g.rnd(1500, 4500), 0.8f, g.rnd(0.0006f, 0.0018f), g.rnd(0.15f, 0.5f) * (1.0f - t), t);
            dull(g.out, 5000);
            peak = 0.4f;
            break;
        }
        case Sfx::SwingCleaver: {  // a heavy cleaver chop: short, low and blunt, a quick stop
            const float dur = g.rnd(0.12f, 0.15f);
            len(dur + 0.04f);
            whoosh(g, dur, 220, 1500 + g.rnd(-150, 150), 0.9f, 1.0f);
            peak = 0.6f;
            break;
        }
        case Sfx::CleaverFinisher: {  // both cleavers cross: two overlapping chops, a scrape where they meet
            len(0.35f);
            whoosh(g, 0.2f, 230, 1600, 0.9f, 1.0f);
            whoosh(g, 0.19f, 200, 1400, 0.9f, 0.9f, g.rnd(0.05f, 0.07f));
            burst(g, g.rnd(3500, 5000), 1.2f, 0.025f, 0.15f, 0.12f);  // the blades glance
            peak = 0.7f;
            break;
        }
        case Sfx::CleaverSecondHit: {  // the second chop of the finisher, ~70 ms after the first hit sound
            len(0.35f);
            const float t0 = g.rnd(0.065f, 0.08f);
            thump(g, g.rnd(200, 260), g.rnd(85, 110), 0.07f, 1.0f, t0);
            burst(g, g.rnd(1000, 1500), 0.8f, 0.015f, 0.6f, t0 + 0.001f);
            burst(g, g.rnd(3000, 5000), 0.7f, 0.004f, 0.3f, t0);
            peak = 0.75f;
            break;
        }
        case Sfx::RifleShot: {  // basic shot: a short crack and a small pressure pop, no boom or bolt (lighter
                                // than the Dampfbuechse); the high crack is kept brief so 0.42 s spam stays easy
            len(0.4f);
            burst(g, g.rnd(2200, 3200), 0.5f, g.rnd(0.0015f, 0.003f), 1.0f);
            burst(g, g.rnd(500, 800), 0.6f, g.rnd(0.015f, 0.025f), 0.8f, 0, true);  // the pressure pop
            thump(g, 220, g.rnd(110, 140), 0.025f, 0.35f);
            hiss(g, 0.01f, 0.006f, 0.0f, g.rnd(0.05f, 0.09f), 3200, 1800, 0.7f, 0.22f, 4.0f);  // gas leaves the muzzle
            tick(g, g.rnd(0.12f, 0.16f), g.rnd(2400, 3000), 0.12f, 2.5f);  // the valve resets
            dull(g.out, 7000);
            peak = 0.8f;
            break;
        }
        case Sfx::RifleVent: {  // the hot barrel vents: a valve clank, a long falling jet, a gurgle of condensate
            len(1.5f);
            modal(g, g.rnd(380, 480), BOX, 0.05f, 0.35f);
            hiss(g, 0.03f, 0.04f, 0.35f, 0.45f, 4200, 1600, 0.6f, 1.0f, 1.5f);
            hiss(g, 0.03f, 0.08f, 0.25f, 0.4f, 1000, 650, 0.6f, 0.4f, 1.5f);
            slosh(g, 0.6f, 0.4f, 0.12f);
            tick(g, g.rnd(1.05f, 1.15f), 2600, 0.25f, 3.0f);  // valve closes
            peak = 0.7f;
            break;
        }
        case Sfx::LegSchuetzeHum: {
            len(1.1f);
            const float f0 = g.rnd(175.0f, 195.0f);
            for (size_t i = 0; i < g.n(); ++i) {
                const float t = Gen::t(i);
                const float env = expEnv(t, 0.03f, 0.42f);
                const float crackle = std::sin(TAU * (f0 * 4.5f + 160.0f * std::sin(TAU * 28.0f * t)) * t);
                const float hum = std::sin(TAU * f0 * t) + 0.55f * std::sin(TAU * f0 * 2.0f * t) + 0.35f * crackle;
                g.out[i] += hum * env * 0.45f;
            }
            for (int k = 0; k < 5; ++k) tick(g, 0.04f + 0.14f * float(k), g.rnd(3200, 5600), 0.35f, 4.0f);
            hiss(g, 0.02f, 0.04f, 0.10f, 0.35f, 4800, 2200, 0.8f, 0.25f, 2.5f);
            peak = 0.78f;
            break;
        }
        case Sfx::LegBollwerkChime: {
            len(1.4f);
            const float f0 = g.rnd(118.0f, 128.0f);
            for (float r : {1.0f, 1.5f, 2.0f, 2.98f, 4.18f}) {
                const float dec = 0.75f / std::sqrt(r);
                const float amp = 0.55f / r;
                for (size_t i = 0; i < g.n(); ++i) {
                    const float t = Gen::t(i);
                    g.out[i] += std::sin(TAU * f0 * r * t) * expEnv(t, 0.008f, dec) * amp;
                }
            }
            thump(g, 160, 58, 0.08f, 0.55f);
            peak = 0.82f;
            break;
        }
        case Sfx::LegFeldscherResonance: {
            len(1.3f);
            const float f0 = g.rnd(325.0f, 340.0f);
            for (float r : {1.0f, 1.25f, 1.5f, 2.0f, 2.5f, 3.0f}) {
                const float amp = 0.38f / std::sqrt(r);
                for (size_t i = 0; i < g.n(); ++i) {
                    const float t = Gen::t(i);
                    const float shim = 0.85f + 0.15f * std::sin(TAU * 6.5f * t + r);
                    g.out[i] += std::sin(TAU * f0 * r * t) * expEnv(t, 0.04f, 0.55f) * amp * shim;
                }
            }
            peak = 0.72f;
            break;
        }
        case Sfx::LegKlingeWhisper: {
            len(1.0f);
            whoosh(g, 0.65f, 380, 2600, 1.6f, 0.75f, 0.02f);
            const float f0 = g.rnd(82.0f, 92.0f);
            for (size_t i = 0; i < g.n(); ++i) {
                const float t = Gen::t(i);
                const float sweep = f0 * (1.0f + 0.45f * std::exp(-t / 0.18f));
                const float env = expEnv(t, 0.02f, 0.38f);
                g.out[i] += (std::sin(TAU * sweep * t) + 0.4f * std::sin(TAU * sweep * 3.01f * t)) * env * 0.48f;
            }
            tick(g, 0.05f, 4400, 0.35f, 6.0f);
            peak = 0.76f;
            break;
        }
        // ---- interface: small, dry mechanics
        case Sfx::UiSkill:  // a lever latches
            len(0.09f);
            tick(g, 0, 3000 + 200 * v, 0.6f, 5.0f);
            tick(g, 0.022f, 1800, 0.5f, 4.0f);
            burst(g, 400, 0.7f, 0.01f, 0.2f, 0, true);
            peak = 0.35f;
            break;
        case Sfx::UiDenied:  // a stuck valve: two dull clunks
            len(0.22f);
            modal(g, 160 + 10 * v, BOX, 0.04f, 1.0f);
            burst(g, 700, 0.8f, 0.02f, 0.4f, 0, true);
            modal(g, 130, BOX, 0.03f, 0.6f, 0.07f);
            peak = 0.4f;
            break;
        case Sfx::UiTarget:  // one fine tick of a dial
            len(0.05f);
            tick(g, 0, 4000 + 300 * v, 0.7f, 6.0f);
            tick(g, 0.012f, 2600, 0.3f, 5.0f);
            peak = 0.25f;
            break;
        case Sfx::UiPanelOpen:  // ratchet up, latch
            len(0.26f);
            for (int c = 0; c < 4; ++c) tick(g, 0.035f * float(c), 2200 + 300 * float(c), 0.5f);
            tick(g, 0.16f, 1500, 0.7f, 3.0f);
            burst(g, 400, 0.7f, 0.012f, 0.3f, 0.16f, true);
            peak = 0.3f;
            break;
        case Sfx::UiPanelClose:  // latch, ratchet down
            len(0.24f);
            tick(g, 0, 1500, 0.7f, 3.0f);
            burst(g, 400, 0.7f, 0.012f, 0.3f, 0, true);
            for (int c = 0; c < 3; ++c) tick(g, 0.06f + 0.035f * float(c), 2800 - 300 * float(c), 0.45f);
            peak = 0.3f;
            break;
        // ---- ambience accents
        case Sfx::AmbClank:  // somewhere iron hits iron, muffled by distance
            len(0.8f);
            modal(g, g.rnd(150, 250), BOX, 0.25f, 1.0f, 0, 0.8f);
            modal(g, g.rnd(500, 700), PLATE, 0.18f, 0.4f, g.rnd(0.08f, 0.16f), 0.8f);
            thump(g, 200, 90, 0.05f, 0.5f);
            dull(g.out, 1800);
            peak = 0.7f;
            break;
        case Sfx::AmbDrip: {  // a drop into a puddle: a tiny tick and a short, small bubble
            len(0.2f);
            tick(g, 0, g.rnd(2500, 4000), 0.4f, 2.0f);
            float ph = 0;
            const float f0 = g.rnd(900, 1300), f1 = f0 * g.rnd(1.15f, 1.3f), d = g.rnd(0.012f, 0.02f);
            for (size_t i = at(g, 0.002f); i < g.n(); ++i) {
                const float t = Gen::t(i) - 0.002f;
                ph += TAU * (f1 + (f0 - f1) * std::exp(-t / 0.008f)) / SR;
                g.out[i] += std::sin(ph) * expEnv(t, 0.001f, d) * 0.5f;
            }
            dull(g.out, 5000);
            peak = 0.45f;
            break;
        }
        case Sfx::AmbGroan: {  // a pipe under strain: stick-slip friction exciting low, damped pipe modes
            len(2.0f);
            std::vector<DampedMode> modes;
            const float f0 = g.rnd(60, 90);
            for (float r : {1.0f, 2.3f, 3.9f, 5.6f}) modes.emplace_back(f0 * r * g.rnd(0.97f, 1.03f), 0.12f, 1.0f / r);
            float next = 0;
            for (size_t i = 0; i < g.n(); ++i) {
                const float t = Gen::t(i);
                const float e = t < 0.4f ? t / 0.4f : t < 1.2f ? 1.0f : std::exp(-(t - 1.2f) / 0.3f);
                float x = 0;
                if (t >= next) {  // the next slip: 25-60 per second, irregular
                    x = g.rnd(0.4f, 1.0f) * (g.rng.next() < 0.5 ? -1.0f : 1.0f);
                    next = t + g.rnd(1.0f / 60, 1.0f / 25);
                }
                x += 0.05f * g.noise();
                float y = 0;
                for (DampedMode& m : modes) y += m.step(x);
                g.out[i] += y * e;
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

SoundBank buildSoundBank(uint32_t seed, const std::string& recordingDir) {
    SoundBank bank;
    bank.sounds.resize(size_t(Sfx::Count));
    bank.recorded.assign(size_t(Sfx::Count), 0);
    if (!recordingDir.empty())
        for (int s = 0; s < int(Sfx::Count); ++s) {
            for (int v = 0; v < MAX_RECORDED_VARIATIONS; ++v) {
                std::vector<float> x;
                std::string err;
                if (!readWav(recordingDir + "/" + sfxName(Sfx(s)) + "_" + std::to_string(v) + ".wav", x, err)) break;
                bank.sounds[size_t(s)].push_back(SoundBuffer::fromFloat(x));
            }
            bank.recorded[size_t(s)] = !bank.sounds[size_t(s)].empty();
        }
    for (int s = 0; s < int(Sfx::Count); ++s)
        if (!bank.recorded[size_t(s)]) bank.sounds[size_t(s)].resize(size_t(sfxVariations(Sfx(s))));
    // every synthesised (sound, variation) is a pure function of the seed: a few threads share the jobs
    std::atomic<int> next{0};
    auto work = [&] {
        for (int job; (job = next.fetch_add(1)) < int(Sfx::Count) * SFX_VARIATIONS;) {
            const int s = job / SFX_VARIATIONS, v = job % SFX_VARIATIONS;
            if (!bank.recorded[size_t(s)] && v < sfxVariations(Sfx(s))) bank.sounds[size_t(s)][size_t(v)] = synthesize(Sfx(s), v, seed);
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
