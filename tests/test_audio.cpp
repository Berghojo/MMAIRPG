// Audio: procedural synthesis, mixer (voices, stealing, panning, limiter), SPSC queue. No device.
#include <chrono>
#include <cmath>
#include <thread>

#include "engine/audio/sounds.hpp"
#include "tests/test.hpp"

using namespace mm;

TEST("Audio: Synthese ist deterministisch und endlich") {
    for (int s = 0; s < int(Sfx::Count); ++s) {
        const SoundBuffer a = synthesize(Sfx(s), 1, 7), b = synthesize(Sfx(s), 1, 7);
        CHECK(a.pcm == b.pcm);
        CHECK(a.pcm.size() > 1000);
        float peak = 0;
        double sum = 0;
        for (float x : a.pcm) {
            CHECK(std::isfinite(x));
            peak = std::max(peak, std::abs(x));
            sum += x;
        }
        CHECK(peak <= 1.0f && peak > 0.1f);
        CHECK(std::abs(sum / double(a.pcm.size())) < 0.02);  // no DC offset
    }
    CHECK(synthesize(Sfx::HitMetal, 0, 7).pcm != synthesize(Sfx::HitMetal, 1, 7).pcm);  // variations differ
}

TEST("Audio: Abstand und Panorama monoton, 0/90/180 Grad korrekt") {
    float l, r;
    const Vec3 right{1, 0, 0};
    Mixer::spatialGains({}, right, {0, 0, -10}, 2, 40, l, r);  // in front
    CHECK_NEAR(l, r, 1e-5);
    Mixer::spatialGains({}, right, {10, 0, 0}, 2, 40, l, r);  // 90 deg right
    CHECK(l < 1e-5f && r > 0.1f);
    Mixer::spatialGains({}, right, {0, 0, 10}, 2, 40, l, r);  // behind
    CHECK_NEAR(l, r, 1e-5);
    float last = 10;
    for (float d = 0.5f; d < 45; d += 0.5f) {
        Mixer::spatialGains({}, right, {0, 0, -d}, 2, 40, l, r);
        CHECK(l + r <= last + 1e-6f);
        last = l + r;
    }
    CHECK(last == 0.0f);  // beyond the max distance: silent
    Mixer::spatialGains({}, right, {0, 0, -1}, 2, 40, l, r);
    CHECK_NEAR(l * l + r * r, 1.0, 1e-4);  // equal power inside the min radius
}

TEST("Audio: Stimmenlimit und Verdraengung der leisesten") {
    SoundBank bank = buildSoundBank(3);
    Mixer m(&bank);
    m.setEnabled(true);
    m.setListener({}, {0, 0, -1}, {0, 1, 0});
    PlayParams loop;
    loop.loop = true;
    for (int i = 0; i < Mixer::VOICES; ++i) m.play(int(Sfx::StepGrass), {0, 0, -30}, loop);  // far and quiet
    std::vector<float> buf(2 * 64);
    m.render(buf.data(), 64);
    CHECK_EQ(m.activeVoices(), Mixer::VOICES);
    m.play(int(Sfx::HitMetal), {0, 0, -1}, loop);  // close: steals one quiet voice
    PlayParams faint = loop;
    faint.gain = 0.001f;
    m.play(int(Sfx::Kill), {0, 0, -39}, faint);  // quieter than everything: dropped
    m.render(buf.data(), 64);
    CHECK_EQ(m.activeVoices(), Mixer::VOICES);
    int metal = 0, kill = 0;
    for (int s : m.playingSounds()) metal += s == int(Sfx::HitMetal), kill += s == int(Sfx::Kill);
    CHECK_EQ(metal, 1);
    CHECK_EQ(kill, 0);
}

TEST("Audio: Limiter haelt Spitze unter 1, kein NaN, CPU im Budget") {
    SoundBank bank = buildSoundBank(5);
    Mixer m(&bank);
    m.setEnabled(true);
    m.setListener({}, {0, 0, -1}, {0, 1, 0});
    PlayParams loud;
    loud.loop = true;
    loud.gain = 4;
    for (int i = 0; i < Mixer::VOICES; ++i) m.play(i % int(Sfx::Count), {float(i % 7) - 3, 0, -1.0f - float(i % 5)}, loud);
    std::vector<float> buf(2 * Mixer::RATE);
    const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < 100; ++k) m.render(buf.data() + size_t(k) * 960, 480);  // 1 s in 10 ms chunks
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK_EQ(m.activeVoices(), Mixer::VOICES);
    float peak = 0;
    for (float x : buf) {
        CHECK(std::isfinite(x));
        peak = std::max(peak, std::abs(x));
    }
    CHECK(peak <= 1.0f && peak > 0.3f);
    CHECK(ms < 50);  // 48 voices for 1 s of audio
}

TEST("Audio: SPSC-Warteschlange unter Nebenlaeufigkeit") {
    static SpscQueue<int, 256> q;
    constexpr int N = 200000;
    long long sum = 0;
    int got = 0, last = -1;
    bool ordered = true;
    std::thread consumer([&] {
        int v;
        while (got < N)
            if (q.pop(v)) {
                ordered = ordered && v == last + 1;
                last = v, sum += v, ++got;
            }
    });
    for (int i = 0; i < N; ++i)
        while (!q.push(i)) std::this_thread::yield();
    consumer.join();
    CHECK(ordered);
    CHECK_EQ(sum, (long long)N * (N - 1) / 2);
}

TEST("Audio: ohne Geraet stummer No-op") {
    SoundBank bank = buildSoundBank(9);
    Mixer m(&bank);  // never enabled: no device / --no-audio
    for (int i = 0; i < 5000; ++i) CHECK_EQ(m.play(int(Sfx::HitFlesh), {}), 0u);
    m.setListener({}, {0, 0, -1}, {0, 1, 0});
    CHECK_EQ(m.droppedCommands(), 0);
    std::vector<float> buf(2 * 128, 1.0f);
    m.render(buf.data(), 128);
    for (float x : buf) CHECK(x == 0.0f);
}

TEST("Audio: Schritte einmal pro Fusskontakt bei Phase 0 und 0,5") {
    CHECK_EQ(footfalls(0.40f, 0.45f), 0);
    CHECK_EQ(footfalls(0.45f, 0.55f), 2);
    CHECK_EQ(footfalls(0.95f, 0.05f), 1);
    CHECK_EQ(footfalls(0.3f, 0.3f), 0);
    // walk 10 strides in small steps: exactly 10 left + 10 right footfalls
    int left = 0, right = 0;
    float ph = 0.1f;
    for (int i = 0; i < 1000; ++i) {
        const float next = std::fmod(ph + 0.01f, 1.0f);
        const int f = footfalls(ph, next);
        left += f & 1, right += (f >> 1) & 1;
        ph = next;
    }
    CHECK_EQ(left, 10);
    CHECK_EQ(right, 10);
}
