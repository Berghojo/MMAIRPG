#include "engine/audio/sounds.hpp"

#include <algorithm>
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

/** Removes DC, fades the tail, normalises to `peak`. */
void finish(std::vector<float>& x, float peak) {
    float hp = 0, prev = 0;
    const float k = 1.0f - TAU * 25.0f / SR;  // 25 Hz high-pass
    for (float& s : x) {
        hp = k * (hp + s - prev);
        prev = s;
        s = hp;
    }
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

void step(Gen& g, float click, float clickQ, float body, float grit, float gritFc) {
    burst(g, click, clickQ, 0.012f, 0.6f);
    thump(g, body * 1.6f, body, 0.035f, 0.5f);
    burst(g, gritFc, 1.2f, 0.05f, grit, 0.008f);
}
}  // namespace

const char* sfxName(Sfx s) {
    static const char* names[] = {"swing1", "swing2", "swing3", "hit_flesh", "hit_metal", "hit_automaton", "kill",
                                  "dodge", "land", "step_cobble", "step_grass", "step_grate", "step_automaton"};
    static_assert(sizeof(names) / sizeof(names[0]) == size_t(Sfx::Count));
    return names[size_t(s)];
}

SoundBuffer synthesize(Sfx s, int variation, uint32_t seed) {
    const uint32_t h = hash3(seed, int(s), variation, 0x50d);
    Gen g(h, 0.1f);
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
        case Sfx::Dodge:
            len(0.45f);
            whoosh(g, 0.3f, 250, 1300, 1.6f, 0.9f);
            for (int k = 0; k < 14; ++k) burst(g, g.rnd(2500, 6000), 2.0f, 0.004f, 0.12f, g.rnd(0.02f, 0.3f));  // cloth
            thump(g, 110, 60, 0.05f, 0.45f, 0.3f);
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
        case Sfx::Count: break;
    }
    finish(g.out, peak);
    return SoundBuffer{std::move(g.out)};
}

SoundBank buildSoundBank(uint32_t seed) {
    SoundBank bank;
    bank.sounds.resize(size_t(Sfx::Count));
    for (int s = 0; s < int(Sfx::Count); ++s)
        for (int v = 0; v < SFX_VARIATIONS; ++v) bank.sounds[size_t(s)].push_back(synthesize(Sfx(s), v, seed));
    return bank;
}

}  // namespace mm
