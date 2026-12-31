// Audio: procedural synthesis, mixer (voices, stealing, panning, limiter), SPSC queue. No device.
#include <iterator>
#include <fstream>
#include <cstring>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <random>
#include <set>
#include <string>
#include <thread>

#include "engine/audio/ambience.hpp"
#include "engine/audio/music.hpp"
#include "engine/audio/sounds.hpp"
#include "engine/audio/wav.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/music_director.hpp"
#include "game/sim/sound_cues.hpp"
#include "game/sim/world_sounds.hpp"
#include "tests/shared_map.hpp"
#include "game/content/ally_defs.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/voice_lines.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/speech_floor.hpp"
#include "game/sim/boss_speech.hpp"
#include "game/sim/titan_speech.hpp"
#include "engine/audio/ogg.hpp"
#include "tests/test.hpp"

using namespace mm;

TEST("Audio: Synthese ist deterministisch und endlich") {
    for (int s = 0; s < int(Sfx::Count); ++s) {
        const SoundBuffer a = synthesize(Sfx(s), 1, 7), b = synthesize(Sfx(s), 1, 7);
        CHECK(a.pcm == b.pcm);
        CHECK(a.pcm.size() > 1000);
        float peak = 0;
        double sum = 0;
        for (float x : a.toFloat()) {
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
    m.setReverb(0.32f, 0.88f, 0.3f);  // the Undercity's reverb runs too
    for (int i = 0; i < Mixer::VOICES; ++i) m.play(i % int(Sfx::Count), {float(i % 7) - 3, 0, -1.0f - float(i % 5)}, loud);
    std::vector<float> buf(2 * Mixer::RATE);
    // CPU: the fastest of 5 renders of 1 s each (wall clock; the minimum ignores a loaded machine)
    double ms = 1e30;
    for (int run = 0; run < 5; ++run) {
        const auto t0 = std::chrono::steady_clock::now();
        for (int k = 0; k < 100; ++k) m.render(buf.data() + size_t(k) * 960, 480);  // 1 s in 10 ms chunks
        ms = std::min(ms, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    CHECK_EQ(m.activeVoices(), Mixer::VOICES);
    float peak = 0;
    for (float x : buf) {
        CHECK(std::isfinite(x));
        peak = std::max(peak, std::abs(x));
    }
    CHECK(peak <= 1.0f && peak > 0.3f);
    CHECK(ms < 50);  // 48 voices + reverb for 1 s of audio (a real regression is several times slower)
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

namespace {
double energy(const std::vector<float>& x, size_t from, size_t to) {
    double e = 0;
    for (size_t i = from; i < std::min(to, x.size()); ++i) e += double(x[i]) * double(x[i]);
    return e;
}
}  // namespace

TEST("Audio: Klangbank parallel gebaut = einzeln synthetisiert, Groesse im Rahmen") {
    const SoundBank bank = buildSoundBank(11);
    CHECK_EQ(bank.sounds.size(), size_t(Sfx::Count));
    for (int s = 0; s < int(Sfx::Count); ++s) {
        CHECK_EQ(bank.sounds[size_t(s)].size(), size_t(sfxVariations(Sfx(s))));
        CHECK(sfxVariations(Sfx(s)) <= SFX_VARIATIONS);  // the parallel build only makes that many
        for (const SoundBuffer& b : bank.sounds[size_t(s)]) CHECK(b.size() > 1000);
        CHECK(bank.sounds[size_t(s)][0].pcm == synthesize(Sfx(s), 0, 11).pcm);
    }
    CHECK(bank.bytes() < 30u * 1000 * 1000);
    CHECK(synthesize(Sfx::LoopCity, 0, 11).pcm != synthesize(Sfx::LoopCity, 0, 12).pcm);  // the seed matters
}

TEST("Audio: Schleifen sind nahtlos (letzte Probe -> erste wie ein normaler Schritt)") {
    for (int s = 0; s < int(Sfx::Count); ++s) {
        if (!sfxLoops(Sfx(s))) continue;
        for (int v = 0; v < sfxVariations(Sfx(s)); ++v) {
            const std::vector<float> x = synthesize(Sfx(s), v, 21).toFloat();
            const size_t n = x.size();
            CHECK(n > size_t(Mixer::RATE / 2));
            std::vector<float> d;
            for (size_t i = 1; i < n; ++i) d.push_back(std::abs(x[i] - x[i - 1]));
            std::sort(d.begin(), d.end());
            const float seam = std::abs(x[0] - x[n - 1]);
            // the crossfade makes the wrap one ordinary step of the signal (a random one: compare against the
            // 99.99th percentile, the 99.9th is hit by chance now and then on the hissier beds)
            CHECK(seam <= d[size_t(double(d.size()) * 0.9999)] + 1e-4f);
            if (Sfx(s) != Sfx::GrenadeFuse) {  // beds: the level does not jump at the seam either
                const size_t w = size_t(Mixer::RATE / 5);
                const double head = energy(x, 0, w), tail = energy(x, n - w, n);
                CHECK(head < tail * 2.5 && tail < head * 2.5);
            }
        }
    }
    // through the mixer: the wrap is as smooth as the buffer itself
    SoundBank bank;
    bank.sounds.push_back({synthesize(Sfx::LoopVent, 0, 21)});
    Mixer m(&bank);
    m.setEnabled(true);
    PlayParams p;
    p.loop = true;
    p.vary = false;  // at pitch 1 the wrap lands exactly on sample n
    p.spatial = false;
    m.play(0, {}, p);
    const int n = int(bank.sounds[0][0].size());
    std::vector<float> out(size_t(n + 4000) * 2);
    m.render(out.data(), n + 4000);
    float worst = 0, atWrap = 0;
    for (int i = 1; i < n + 4000; ++i) {
        const float step = std::abs(out[size_t(2 * i)] - out[size_t(2 * i - 2)]);
        worst = std::max(worst, step);
        if (i == n) atWrap = step;
    }
    CHECK(atWrap <= worst);
    CHECK(energy(out, size_t(2 * n), size_t(2 * n + 4000)) > 0);  // still playing after one period
}

TEST("Audio: Hall-Impulsantwort klingt ab und bleibt endlich") {
    Reverb r;
    CHECK(r.memoryUsed() <= Reverb::MEMORY);
    r.set(1.0f, 0.88f, 0.3f);  // the Undercity's room
    r.snap();
    const int blocks = 6 * Mixer::RATE / 256;
    std::vector<float> out(size_t(blocks) * 256 * 2, 0.0f);
    std::vector<float> in(256, 0.0f);
    for (int b = 0; b < blocks; ++b) {
        in[0] = b == 0 ? 1.0f : 0.0f;
        r.process(in.data(), out.data() + size_t(b) * 512, 256);
    }
    for (float x : out) CHECK(std::isfinite(x));
    const size_t half = size_t(Mixer::RATE);  // 0.5 s of stereo samples
    const double first = energy(out, 0, half), last = energy(out, out.size() - half, out.size());
    CHECK(first > 1e-6);
    CHECK(last < first * 1e-4);  // > 40 dB down after 5.5 s
    double prev = 1e30;
    for (size_t k = 1; k < 12; ++k) {  // the tail keeps falling (0.5 s windows after the first)
        const double e = energy(out, k * half, (k + 1) * half);
        CHECK(e < prev * 1.05);
        prev = e;
    }
    // the largest room still decays (feedback < 1)
    Reverb big;
    big.set(1, 1, 0);
    big.snap();
    std::vector<float> o2(size_t(Mixer::RATE) * 2 * 20, 0.0f);
    for (size_t b = 0; b * 256 < o2.size() / 2; ++b) {
        in[0] = b == 0 ? 1.0f : 0.0f;
        big.process(in.data(), o2.data() + b * 512, int(std::min<size_t>(256, o2.size() / 2 - b * 256)));
    }
    for (float x : o2) CHECK(std::isfinite(x));
    CHECK(energy(o2, o2.size() - 2 * half, o2.size()) < energy(o2, 0, 2 * half) * 0.1);
}

TEST("Audio: Hall nur auf Sfx/Ambience, UI bleibt trocken") {
    SoundBank bank;
    bank.sounds.push_back({synthesize(Sfx::UiTarget, 0, 3)});
    Mixer m(&bank);
    m.setEnabled(true);
    m.setReverb(0.5f, 0.9f, 0.3f);
    PlayParams p;
    p.spatial = false;
    p.bus = Bus::Ui;
    m.play(0, {}, p);
    std::vector<float> out(size_t(Mixer::RATE) * 2);
    m.render(out.data(), Mixer::RATE);
    const size_t after = bank.sounds[0][0].size() * 2 + 512;
    CHECK(energy(out, after, out.size()) == 0.0);  // nothing after the click: no tail
    p.bus = Bus::Sfx;
    m.play(0, {}, p);
    m.render(out.data(), Mixer::RATE);
    CHECK(energy(out, after, out.size()) > 1e-9);  // the same click on the Sfx bus rings on
}

TEST("Audio: Atmo-Ueberblendung ueber 2 s mit konstanter Leistung") {
    BedWeights t = bedTargets(false, 0.0f);
    CHECK_NEAR(t[0], 1, 1e-6);
    t = bedTargets(false, 1.0f);
    CHECK_NEAR(t[1], 1, 1e-6);
    t = bedTargets(true, 1.0f);
    CHECK_NEAR(t[2], 1, 1e-6);
    t = bedTargets(false, 0.5f);
    CHECK(t[0] > 0.1f && t[1] > 0.1f);
    CHECK_NEAR(t[0] + t[1], 1, 1e-5);

    BedFader f(2.0f);
    f.snap(bedTargets(false, 0));
    const BedWeights under = bedTargets(true, 0);
    for (int i = 0; i < 10; ++i) f.update(under, 0.1f);  // 1 s: halfway
    CHECK_NEAR(f.weight(Bed::World), 0.5, 1e-4);
    CHECK_NEAR(f.weight(Bed::Undercity), 0.5, 1e-4);
    float prevUnder = 0;
    for (int i = 0; i < 12; ++i) {
        const float p = f.gain(Bed::World) * f.gain(Bed::World) + f.gain(Bed::City) * f.gain(Bed::City) +
                        f.gain(Bed::Undercity) * f.gain(Bed::Undercity);
        CHECK_NEAR(p, 1.0, 1e-4);  // equal power throughout
        CHECK(f.gain(Bed::Undercity) >= prevUnder);
        prevUnder = f.gain(Bed::Undercity);
        f.update(under, 0.1f);
    }
    CHECK_NEAR(f.weight(Bed::Undercity), 1, 1e-6);  // done after 2 s
    CHECK_NEAR(f.gain(Bed::World), 0, 1e-6);
    const ReverbSetting out = environmentReverb(bedTargets(false, 0)), city = environmentReverb(bedTargets(false, 1)),
                        cave = environmentReverb(bedTargets(true, 0));
    CHECK(out.wet > 0 && out.wet < city.wet);
    CHECK( cave.wet > city.wet * 2 && cave.room > city.room);
}

TEST("Audio: Dampfventil-Pool startet/stoppt nach Abstand, hoechstens 4 Stimmen") {
    std::vector<Vec3> vents;
    for (int i = 0; i < 40; ++i) vents.push_back({float(i) * 5, 0, 0});
    LoopPool pool;
    int starts = 0, stops = 0;
    uint32_t next = 1;
    auto start = [&](int) { ++starts; return next++; };
    auto stop = [&](uint32_t) { ++stops; };
    pool.update({0, 0, 0}, vents, 0, start, stop);
    CHECK_EQ(pool.active(), 4);  // 0, 5, 10, 15 m
    for (const auto& s : pool.slots()) CHECK(vents[size_t(s.index)].x <= 16);
    for (float x = 0; x <= 100; x += 0.5f) {  // walk along the row
        pool.update({x, 0, 0}, vents, 0, start, stop);
        CHECK(pool.active() <= LoopPool::VOICES);
        for (const auto& s : pool.slots())
            if (s.index >= 0) CHECK(std::abs(vents[size_t(s.index)].x - x) <= pool.stopDist + 0.5f);
    }
    CHECK_EQ(starts - stops, pool.active());
    CHECK(starts < 60);  // no thrashing: about one start per vent passed
    pool.update({1000, 0, 0}, vents, 0, start, stop);
    CHECK_EQ(pool.active(), 0);
    pool.update({0, 0, 0}, vents, 0, start, stop);
    pool.update({0, 0, 0}, {vents[0]}, 1, start, stop);  // another list (into the Undercity): all restart
    CHECK_EQ(pool.active(), 1);
    CHECK_EQ(starts - stops, 1);
}

TEST("Audio: jede Klassenfaehigkeit hat ihren Klang, Telegraphen-Start/-Ende") {
    for (int c = 0; c < int(game::ClassId::Count); ++c)
        for (int k = 0; k < game::SKILL_SLOTS; ++k) {
            Sfx s;
            CHECK(game::skillEventSound(game::ClassId(c), k, s));
            const game::SkillDef& def = game::classDef(game::ClassId(c)).skills[size_t(k)];
            int audible = 0;
            for (int m = 0; m < def.markerCount; ++m) {
                float gain = 0;
                if (game::abilityMarkSound(def, m, s, gain)) {
                    CHECK(gain > 0);
                    ++audible;
                }
            }
            CHECK(audible > 0);
        }
    Sfx s;
    CHECK(!game::skillEventSound(game::ClassId::Klinge, -1, s));
    CHECK(!game::skillEventSound(game::ClassId::Klinge, game::SKILL_SLOTS, s));

    game::TelegraphWatch w;
    std::vector<game::Telegraph> tg(2);
    tg[0].owner = 1, tg[0].center = {1, 2}, tg[0].from = game::Faction::Player;
    tg[1].owner = 2, tg[1].center = {5, 5};
    int started = 0, ended = 0, blasts = 0;
    auto onStart = [&](const game::Telegraph& t) -> uint32_t { return uint32_t(++started * 10 + t.owner); };
    auto onEnd = [&](const game::TelegraphWatch::Item& it) {
        ++ended;
        if (it.from == game::Faction::Player) blasts += it.voice == 11;
    };
    w.update(tg, onStart, onEnd);
    w.update(tg, onStart, onEnd);  // unchanged: nothing new
    CHECK_EQ(started, 2);
    CHECK_EQ(ended, 0);
    tg[1].time = 0.5f;  // winding up does not make it a new one
    tg.erase(tg.begin());  // the grenade goes off
    w.update(tg, onStart, onEnd);
    CHECK_EQ(started, 2);
    CHECK_EQ(ended, 1);
    CHECK_EQ(blasts, 1);
    tg.clear();
    w.update(tg, onStart, onEnd);
    CHECK_EQ(ended, 2);
    CHECK_EQ(w.size(), size_t(0));
}

namespace {
std::set<Sfx> soundsOfPath(int slot, const game::AbilityBuild& build, game::ClassId cls = game::ClassId::Ronin) {
    const game::SkillDef& def = game::abilityDef(game::classDef(cls).skills[size_t(slot)].id, build);
    std::set<Sfx> heard;
    for (int k = 0; k < def.triggerCount; ++k)
        for (const bool blast : {false, true}) {
            Sfx s;
            float gain = 0;
            if (!game::evolvedSound(def, k, s, gain, blast)) continue;
            CHECK(gain > 0 && gain <= 1);
            heard.insert(s);
        }
    return heard;
}
}  // namespace

TEST("Audio: die Pfade des Bollwerks klingen nach Beben, Feuer und heiligem Licht") {
    enum Slot { Piston, Bastion, Ram };
    const auto heard = [](int slot, const game::AbilityBuild& build) { return soundsOfPath(slot, build, game::ClassId::Bollwerk); };
    CHECK(heard(Bastion, game::buildOf(3, 0, 0)).count(Sfx::ImpactQuake) && heard(Ram, game::buildOf(3, 0, 0)).count(Sfx::ImpactQuake));
    CHECK(heard(Piston, game::buildOf(0, 3, 0)).count(Sfx::RiftBlast) && heard(Ram, game::buildOf(0, 3, 0)).count(Sfx::FireBlast));
    CHECK(heard(Bastion, game::buildOf(0, 0, 3)).count(Sfx::SkGuard) && !heard(Bastion, game::buildOf(0, 0, 3)).count(Sfx::IceWall));
}

TEST("Audio: die Pfade der Klinge klingen nach Blitz, Gift und Dampf") {
    const game::AbilityBuild storm = game::buildOf(3, 0, 0), venom = game::buildOf(0, 3, 0), steam = game::buildOf(0, 0, 3);
    for (const int slot : {0, 1, 2, 3, 4}) {
        CHECK(soundsOfPath(slot, storm, game::ClassId::Klinge).count(Sfx::StormBurst));
        CHECK(soundsOfPath(slot, venom, game::ClassId::Klinge).count(Sfx::NatureBurst));
    }
    for (const int slot : {0, 1, 3}) CHECK(soundsOfPath(slot, steam, game::ClassId::Klinge).count(Sfx::SteamMarkBurst));
    CHECK(soundsOfPath(2, steam, game::ClassId::Klinge).count(Sfx::SteamBurst));
}

TEST("Audio: die Pfade des Ronin klingen nach Dampf, Feuer und Eis") {
    const game::AbilityBuild steam = game::buildOf(3, 0, 0), heat = game::buildOf(0, 3, 0), cold = game::buildOf(0, 0, 3);
    enum Slot { Sickle, Spirit, Stance, Cloud, Seal };
    CHECK(soundsOfPath(Sickle, steam).count(Sfx::SteamMarkBurst));
    CHECK(soundsOfPath(Spirit, steam).count(Sfx::SteamBurst) && soundsOfPath(Spirit, steam).count(Sfx::SteamMark));
    CHECK(soundsOfPath(Stance, steam).count(Sfx::SteamCloud) && soundsOfPath(Stance, steam).count(Sfx::ParryWave));
    CHECK(soundsOfPath(Seal, steam).count(Sfx::Suction));
    CHECK(soundsOfPath(Sickle, heat).count(Sfx::FireOverheat) && soundsOfPath(Sickle, heat).count(Sfx::FireBlast));
    CHECK(soundsOfPath(Spirit, heat).count(Sfx::FireIgnite) && soundsOfPath(Cloud, heat).count(Sfx::FireConsume));
    CHECK(soundsOfPath(Seal, heat).count(Sfx::MagmaOpen) && soundsOfPath(Seal, heat).count(Sfx::RiftTear) && soundsOfPath(Seal, heat).count(Sfx::RiftBlast));
    CHECK(soundsOfPath(Sickle, cold).count(Sfx::IceWall) && soundsOfPath(Seal, cold).count(Sfx::IceGround) && soundsOfPath(Seal, cold).count(Sfx::IceFreeze));
    CHECK(soundsOfPath(Stance, cold).count(Sfx::IceStill) && soundsOfPath(Stance, cold).count(Sfx::IceCollapse) && soundsOfPath(Cloud, cold).count(Sfx::IceClone) && soundsOfPath(Seal, cold).count(Sfx::IceClone));
    for (int slot = 0; slot < game::SKILL_SLOTS; ++slot)
        for (const Sfx s : soundsOfPath(slot, steam)) CHECK(s != Sfx::FireBlast && s != Sfx::FireIgnite && s != Sfx::FrostBurst);
}

TEST("Audio: die Pfade des Feldschers klingen nach Blut, Licht und Technik") {
    const auto heard = [](int slot, const game::AbilityBuild& build) { return soundsOfPath(slot, build, game::ClassId::Feldscher); };
    const game::AbilityBuild blood = game::buildOf(3, 0, 0), holy = game::buildOf(0, 3, 0), tech = game::buildOf(0, 0, 3);
    enum Slot { Lantern, Infusion, Beacon, Ward, Lifeline };
    CHECK(heard(Lantern, blood).count(Sfx::BloodDrain) && !heard(Lantern, blood).count(Sfx::SteamMarkBurst));
    CHECK(heard(Beacon, blood).count(Sfx::BloodDrain) && heard(Ward, blood).count(Sfx::BloodBurst) && heard(Ward, blood).count(Sfx::BloodPool));
    CHECK(heard(Lantern, holy).count(Sfx::HolyBeam) && heard(Beacon, holy).count(Sfx::HolyGround) && heard(Lifeline, holy).count(Sfx::HolyBless));
    CHECK(heard(Beacon, tech).count(Sfx::TechCharge) && heard(Lifeline, tech).count(Sfx::TechDrone) && heard(Ward, tech).count(Sfx::TechArc));
    const std::set<Sfx> strange{Sfx::FireBlast, Sfx::FireIgnite, Sfx::FrostBurst, Sfx::SteamBurst, Sfx::SteamMarkBurst};
    for (int slot = 0; slot < game::SKILL_SLOTS; ++slot)
        for (const game::AbilityBuild& build : {blood, holy, tech})
            for (const Sfx s : heard(slot, build)) CHECK(!strange.count(s));
    Sfx out;
    CHECK(game::remedySound(game::BodyFlourish::Saved, out) && out == Sfx::HolySaved);
    CHECK(!game::remedySound(game::BodyFlourish::Shattered, out));
}

TEST("Audio: ausgeblendete Atmo-Schicht wird nie verdraengt") {
    SoundBank bank = buildSoundBank(3);
    Mixer m(&bank);
    m.setEnabled(true);
    m.setListener({}, {0, 0, -1}, {0, 1, 0});
    PlayParams bed;
    bed.loop = true, bed.spatial = false, bed.gain = 0, bed.bus = Bus::Ambience, bed.priority = NEVER_STEAL;
    m.play(int(Sfx::LoopUndercity), {}, bed);
    PlayParams loud;
    loud.loop = true;
    for (int i = 0; i < Mixer::VOICES + 10; ++i) m.play(int(Sfx::HitMetal), {0, 0, -1}, loud);
    std::vector<float> buf(2 * 64);
    m.render(buf.data(), 64);
    int beds = 0;
    for (int s : m.playingSounds()) beds += s == int(Sfx::LoopUndercity);
    CHECK_EQ(beds, 1);
    CHECK_EQ(m.activeVoices(), Mixer::VOICES);
}

TEST("Audio: Ausweichen ist ein kurzer Dash-Klang ohne Aufprall") {
    for (Sfx s : {Sfx::Dodge, Sfx::DodgeAutomaton}) {
        CHECK_EQ(sfxVariations(s), 3);
        for (int v = 0; v < 3; ++v) {
            const SoundBuffer b = synthesize(s, v, 5);
            CHECK(b.pcm == synthesize(s, v, 5).pcm);
            CHECK(b.size() >= size_t(Mixer::RATE * 0.15f) && b.size() <= size_t(Mixer::RATE * 0.2f) + 1);
        }
    }
    CHECK(synthesize(Sfx::Dodge, 0, 5).pcm != synthesize(Sfx::Dodge, 1, 5).pcm);
}

TEST("Audio: Atmo-Schichten leise unter dem Spiel (-40..-35 dBFS RMS)") {
    for (size_t b = 0; b < BEDS; ++b) {
        const Sfx s = b == 0 ? Sfx::LoopWorld : b == 1 ? Sfx::LoopCity : Sfx::LoopUndercity;
        const std::vector<float> x = synthesize(s, 0, 31).toFloat();
        const double rms = std::sqrt(energy(x, 0, x.size()) / double(x.size()));
        CHECK_NEAR(rms, LOOP_RMS, 0.01);
        const double db = 20 * std::log10(rms * bedLevel(Bed(b)) * 0.7071);  // centred: -3 dB per channel
        CHECK(db > -40 && db < -35);
    }
    CHECK(bedLevel(Bed::World) <= bedLevel(Bed::City));  // the wind is the quietest bed
}

TEST("Audio: Aufnahme ersetzt Synthese, fehlende Datei faellt auf Synthese zurueck") {
    const auto dir = std::filesystem::temp_directory_path() / ("mm_audio_rec_" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(dir);
    // two recordings for HitMetal: one at 48 kHz, one stereo at 24 kHz (mixed down and resampled)
    std::vector<float> a(4800), b(2 * 2400);
    for (size_t i = 0; i < a.size(); ++i) a[i] = 0.5f * std::sin(float(i) * 0.05f) * (1.0f - float(i) / float(a.size()));
    for (size_t i = 0; i < 2400; ++i) b[2 * i] = 0.4f, b[2 * i + 1] = 0.2f;
    CHECK(writeWav((dir / (std::string(sfxName(Sfx::HitMetal)) + "_0.wav")).string(), a, 1, Mixer::RATE));
    CHECK(writeWav((dir / (std::string(sfxName(Sfx::HitMetal)) + "_1.wav")).string(), b, 2, 24000));
    // a gap stops the numbering: _3 without _2 is ignored
    CHECK(writeWav((dir / (std::string(sfxName(Sfx::HitMetal)) + "_3.wav")).string(), a, 1, Mixer::RATE));
    CHECK(writeWav((dir / (std::string(sfxName(Sfx::LoopWorld)) + "_0.wav")).string(), a, 1, Mixer::RATE));
    if (std::FILE* f = std::fopen((dir / (std::string(sfxName(Sfx::HitFlesh)) + "_0.wav")).string().c_str(), "wb"))
        std::fputs("RIFF....WAVEjunk", f), std::fclose(f);

    const SoundBank rec = buildSoundBank(5, dir.string());
    const SoundBank syn = buildSoundBank(5);
    std::filesystem::remove_all(dir);
    CHECK(rec.recordedCount() == 2);
    CHECK(rec.recorded[size_t(Sfx::HitMetal)] == 1);
    CHECK(rec.recorded[size_t(Sfx::LoopWorld)] == 1);
    CHECK(rec.sounds[size_t(Sfx::HitMetal)].size() == 2);
    const std::vector<float> got = rec.sounds[size_t(Sfx::HitMetal)][0].toFloat();
    CHECK(got.size() == a.size());
    float err = 0;
    for (size_t i = 0; i < a.size() && i < got.size(); ++i) err = std::max(err, std::abs(got[i] - a[i]));
    CHECK(err < 1e-3f);
    const std::vector<float> got1 = rec.sounds[size_t(Sfx::HitMetal)][1].toFloat();
    CHECK(std::abs(int(got1.size()) - 4800) <= 2);
    CHECK(std::abs(got1[got1.size() / 2] - 0.3f) < 1e-3f);
    for (Sfx s : {Sfx::HitFlesh, Sfx::Dodge}) {
        CHECK(rec.recorded[size_t(s)] == 0);
        CHECK(rec.sounds[size_t(s)].size() == syn.sounds[size_t(s)].size());
        CHECK(rec.sounds[size_t(s)][0].toFloat() == syn.sounds[size_t(s)][0].toFloat());
    }
    std::vector<float> x;
    std::string e;
    CHECK(!readWav((dir / "fehlt.wav").string(), x, e) && !e.empty());
}

TEST("Audio: alle Spielklaenge liegen als echte CC0-WAV-Aufnahmen vor") {
    const SoundBank bank = buildSoundBank(1, MM_AUDIO_DIR);
    CHECK_EQ(bank.recordedCount(), int(Sfx::Count));
    for (int s = 0; s < int(Sfx::Count); ++s) {
        CHECK(bank.recorded[size_t(s)] == 1);
        CHECK(!bank.sounds[size_t(s)].empty());
        for (const SoundBuffer& buf : bank.sounds[size_t(s)]) {
            CHECK(buf.size() > 1000);
            const std::vector<float> x = buf.toFloat();
            float peak = 0;
            double sum = 0;
            for (float v : x) {
                CHECK(std::isfinite(v));
                peak = std::max(peak, std::abs(v));
                sum += v;
            }
            CHECK(peak <= 1.0f && peak > 0.05f);
            CHECK(std::abs(sum / double(x.size())) < 0.02);
        }
        if (sfxLoops(Sfx(s))) {
            for (const SoundBuffer& buf : bank.sounds[size_t(s)]) {
                const std::vector<float> x = buf.toFloat();
                const size_t n = x.size();
                CHECK(n > size_t(Mixer::RATE / 2));
                const float seam = std::abs(x[0] - x[n - 1]);
                CHECK(seam < 0.05f);
                if (Sfx(s) != Sfx::GrenadeFuse) {
                    const double rms = std::sqrt(energy(x, 0, n) / double(n));
                    CHECK_NEAR(rms, LOOP_RMS, 0.015);
                }
            }
        }
    }
}

TEST("Audio: jede Grundangriffs-Art hat ihren Klang (Saebel, Schild, Laterne, Hackmesser, Gewehr)") {
    using game::AttackStyle;
    for (int k = 0; k < 3; ++k) CHECK(game::swingCue(AttackStyle::Sword, k).sfx == Sfx(int(Sfx::Swing1) + k));  // enemies
    CHECK(game::swingCue(AttackStyle::SabreShield, 0).sfx == Sfx::SwingSabre);
    CHECK(game::swingCue(AttackStyle::SabreShield, 2).sfx != Sfx::SwingSabre);  // the bash: a heavier shove
    CHECK(game::hitCue(AttackStyle::SabreShield, 2) == game::HitCue::ShieldBash);
    CHECK(game::hitCue(AttackStyle::SabreShield, 0) == game::HitCue::Material);
    CHECK(game::swingCue(AttackStyle::LanternStaff, 1).sfx == Sfx::SwingStaff);
    // Klinge: cleavers alternate sides, the finisher is centred and chops twice
    CHECK(game::swingCue(AttackStyle::DualCleaver, 0).side == -game::swingCue(AttackStyle::DualCleaver, 1).side);
    CHECK(game::swingCue(AttackStyle::DualCleaver, 2).side == game::swingCue(AttackStyle::DualCleaver, 0).side);
    CHECK(game::swingCue(AttackStyle::DualCleaver, 0).side != 0);
    CHECK(game::swingCue(AttackStyle::DualCleaver, 3).sfx == Sfx::CleaverFinisher && game::swingCue(AttackStyle::DualCleaver, 3).side == 0);
    CHECK(game::hitCue(AttackStyle::DualCleaver, 3) == game::HitCue::MaterialPlusSecondChop);
    // rifle: the shot comes with CombatEvent::Shot, the Swing of step 1 is the vent
    CHECK(game::swingCue(AttackStyle::Rifle, 0).silent);
    CHECK(!game::swingCue(AttackStyle::Rifle, 1).silent && game::swingCue(AttackStyle::Rifle, 1).sfx == Sfx::RifleVent);

    // the second chop starts ~70 ms in (the first is the ordinary hit sound)
    const std::vector<float> chop = synthesize(Sfx::CleaverSecondHit, 0, 3).toFloat();
    CHECK(energy(chop, 0, size_t(0.06f * Mixer::RATE)) < 1e-4 * energy(chop, 0, chop.size()));
}

TEST("Audio: Grundschuss leichter als die Dampfbuechse, Dauerfeuer ermuedet nicht") {
    double shot = 0, skill = 0;
    size_t shotLen = 0, skillLen = 0;
    std::vector<std::vector<int16_t>> takes;
    for (int v = 0; v < sfxVariations(Sfx::RifleShot); ++v) {
        const SoundBuffer b = synthesize(Sfx::RifleShot, v, 9);
        const std::vector<float> x = b.toFloat();
        shot += energy(x, 0, x.size()), shotLen += x.size();
        takes.push_back(b.pcm);
    }
    for (int v = 0; v < sfxVariations(Sfx::SkShot); ++v) {
        const std::vector<float> x = synthesize(Sfx::SkShot, v, 9).toFloat();
        skill += energy(x, 0, x.size()), skillLen += x.size();
    }
    CHECK(sfxVariations(Sfx::RifleShot) >= 5);
    for (size_t i = 1; i < takes.size(); ++i) CHECK(takes[i] != takes[0]);  // every take differs
    CHECK(shot / double(sfxVariations(Sfx::RifleShot)) < 0.6 * skill / double(sfxVariations(Sfx::SkShot)));  // lighter
    CHECK(shotLen / size_t(sfxVariations(Sfx::RifleShot)) < skillLen / size_t(sfxVariations(Sfx::SkShot)));  // shorter

    // 12 shots at the 0.42 s cadence at the game's level, close to the camera: well clear of the limiter and
    // no louder on average than a single Dampfbuechse shot at its level
    const SoundBank bank = buildSoundBank(9);
    auto render = [&](Sfx s, int shots, float gain, std::vector<float>& out) {
        Mixer m(&bank);
        m.setEnabled(true);
        m.setListener({0, 2.2f, 3.5f}, {0, 0, -1}, {0, 1, 0});
        PlayParams p;
        p.gain = gain;
        const int cadence = int(0.42f * Mixer::RATE), n = cadence * 12;
        out.assign(size_t(n) * 2, 0.0f);
        for (int k = 0; k < 12; ++k) {
            if (k < shots) m.play(int(s), {0, 1.35f, -0.5f}, p);
            m.render(out.data() + size_t(k) * size_t(cadence) * 2, cadence);
        }
    };
    std::vector<float> spam, single;
    render(Sfx::RifleShot, 12, 0.6f, spam);
    render(Sfx::SkShot, 1, 1.0f, single);
    float peak = 0;
    for (float x : spam) peak = std::max(peak, std::abs(x));
    CHECK(peak < 0.5f);
    const size_t first = size_t(0.42f * Mixer::RATE) * 2;
    CHECK(energy(spam, 0, first) < 0.5 * energy(single, 0, first));  // one basic shot vs one skill shot
}

namespace {
SoundBank constantTakes(int takes, size_t samples) {
    SoundBank bank;
    bank.sounds.emplace_back();
    for (int k = 0; k < takes; ++k) bank.sounds[0].push_back(SoundBuffer::fromFloat(std::vector<float>(samples, 0.1f * float(k + 1))));
    return bank;
}

PlayParams plain() {
    PlayParams p;
    p.spatial = false, p.vary = false, p.reverb = 0;
    return p;
}

class SteadyMusic : public MusicSource {
public:
    void mix(float* stereo, int frames) override { std::fill(stereo, stereo + 2 * frames, 0.5f); }
};

double loudnessOf(const std::vector<float>& x) { return std::sqrt(energy(x, 0, x.size()) / double(x.size())); }
}  // namespace

TEST("Audio: nie zweimal dieselbe Aufnahme hintereinander, alle kommen vor") {
    constexpr int TAKES = 4, PLAYS = 200;
    const SoundBank bank = constantTakes(TAKES, 64);
    Mixer m(&bank);
    m.setEnabled(true);
    std::vector<float> out(2 * 256);
    std::set<int> heard;
    int last = -1;
    for (int i = 0; i < PLAYS; ++i) {
        m.play(0, {}, plain());
        m.render(out.data(), 256);
        const int take = int(std::lround(out[2 * 32] / 0.7071f * 10));
        CHECK(take != last);
        heard.insert(take);
        last = take;
    }
    CHECK_EQ(int(heard.size()), TAKES);
}

TEST("Audio: Lautstaerke zaehlt ab dem Helden, Richtung ab der Kamera") {
    const Vec3 eye{0, 0, 0}, right{1, 0, 0}, hero{0, 0, -5};
    float l, r, fromEyeL, fromEyeR;
    Mixer::spatialGains(eye, right, hero, hero, 2, 40, l, r);
    Mixer::spatialGains(eye, right, hero, 2, 40, fromEyeL, fromEyeR);
    CHECK_NEAR(l * l + r * r, 1.0, 1e-4);
    CHECK(l > fromEyeL * 2);
    Mixer::spatialGains(eye, right, hero, {6, 0, -5}, 2, 40, l, r);
    CHECK(r > l * 1.5f);
}

TEST("Audio: hoechstens sechs Stimmen je Klang, der aelteste weicht") {
    const SoundBank bank = constantTakes(2, size_t(Mixer::RATE));
    Mixer m(&bank);
    m.setEnabled(true);
    std::vector<float> out(2 * 2400);
    for (int i = 0; i < 20; ++i) {
        m.play(0, {}, plain());
        m.render(out.data(), 2400);
        CHECK(m.activeVoices() <= Mixer::VOICES_PER_SOUND + 1);
    }
    CHECK(m.activeVoices() >= Mixer::VOICES_PER_SOUND);
}

TEST("Audio: ein schwerer Treffer drueckt Musik kurz weg, danach kehrt sie zurueck") {
    const SoundBank bank = constantTakes(1, 256);
    SteadyMusic music;
    Mixer m(&bank);
    m.setMusic(&music);
    m.setEnabled(true);
    std::vector<float> out(2 * 2400);
    auto level = [&] {
        m.render(out.data(), 2400);
        return std::abs(out[2 * 2399]);
    };
    level();
    const float before = level();
    PlayParams blow = plain();
    blow.duck = 0.5f;
    m.play(0, {}, blow);
    CHECK(level() < before * 0.65f);
    for (int i = 0; i < 60; ++i) level();
    CHECK_NEAR(level(), before, before * 0.02);
}

TEST("Audio: fehlende Aufnahmen neuer Klaenge klingen wie ihr Ersatz, der selbst synthetisiert ist") {
    for (int s = 0; s < int(Sfx::Count); ++s) {
        const Sfx base = synthesisOf(Sfx(s));
        CHECK(synthesisOf(base) == base);
        CHECK(sfxLoops(Sfx(s)) == sfxLoops(base));
    }
}

TEST("Audio: jede Faehigkeit hat einen eigenen Klang beim Ausholen") {
    std::set<Sfx> casts;
    for (int c = 0; c < int(game::ClassId::Count); ++c)
        for (int k = 0; k < game::SKILL_SLOTS; ++k) {
            Sfx s;
            CHECK(game::skillEventSound(game::ClassId(c), k, s));
            casts.insert(s);
        }
    CHECK_EQ(int(casts.size()), int(game::ClassId::Count) * game::SKILL_SLOTS);
}

TEST("Audio: Mauern, Holz, Glas und Metall antworten verschieden auf Schuss und Schlag") {
    using game::FloorKind;
    std::set<Sfx> shots;
    for (FloorKind wall : {FloorKind::Stone, FloorKind::Metal, FloorKind::Wood, FloorKind::Glass, FloorKind::Dirt, FloorKind::Water}) shots.insert(game::wallHit(wall, true).sfx);
    CHECK_EQ(shots.size(), size_t(6));
    CHECK(game::wallHit(FloorKind::Metal, false).sfx == Sfx::HitMetal);
    CHECK(game::wallHit(FloorKind::Stone, true).ricochet && !game::wallHit(FloorKind::Stone, false).ricochet);
    CHECK(game::wallHit(FloorKind::Unknown, false).sfx == Sfx::HitStone);
    CHECK(game::floorKindOf("amber_window") == FloorKind::Glass);
    CHECK(game::floorKindOf("boards_red") == FloorKind::Wood);
}

TEST("Audio: Treffer klingen nach Waffe und Ziel") {
    using game::AttackStyle;
    using game::BodyMaterial;
    CHECK(game::materialHit({BodyMaterial::Machine}, true) == Sfx::HitAutomaton);
    CHECK(game::materialHit({BodyMaterial::Plate}, true) == Sfx::HitMetal);
    CHECK(game::materialHit({BodyMaterial::Flesh, true}, true) == Sfx::HitMetal);
    CHECK(game::materialHit({BodyMaterial::Flesh}, true) == Sfx::HitBlade);
    CHECK(game::materialHit({BodyMaterial::Flesh}, false) == Sfx::HitFlesh);
    CHECK(game::materialHit({BodyMaterial::Wood}, true) == Sfx::HitWood);
    CHECK(game::materialHit({BodyMaterial::Stone}, true) == Sfx::HitStone);
    CHECK(game::materialHit({BodyMaterial::Spirit}, true) == Sfx::HitSpirit);
    CHECK(game::hitPitch(0.7f) > game::hitPitch(1.0f) && game::hitPitch(1.0f) > game::hitPitch(1.8f));
    CHECK(game::cutsWithBlade(AttackStyle::SabreShield, 0) && !game::cutsWithBlade(AttackStyle::SabreShield, 2));
    CHECK(!game::cutsWithBlade(AttackStyle::LanternStaff, 0) && !game::cutsWithBlade(AttackStyle::Rifle, 0));
    CHECK(game::blowDuck(true, false) > game::blowDuck(false, true));
    CHECK_EQ(game::blowDuck(false, false), 0.0f);
}

TEST("Audio: jede Gegnerfraktion hat eigene Stimmen, Helden je Geschlecht") {
    std::set<Sfx> voices;
    for (const game::EnemyFaction& faction : game::enemyCatalog().factions)
        for (game::FoeVoice moment : {game::FoeVoice::Attack, game::FoeVoice::Pain, game::FoeVoice::Death}) {
            Sfx s;
            CHECK(game::foeVoice(faction.id, moment, s));
            CHECK(std::string(sfxName(s)).rfind("foe_", 0) == 0);
            voices.insert(s);
        }
    CHECK_EQ(voices.size(), game::enemyCatalog().factions.size() * 3);
    Sfx unused;
    CHECK(!game::foeVoice("unbekannt", game::FoeVoice::Pain, unused));
    CHECK(game::heroVoice(game::Sex::Male, game::HeroVoice::Death) == Sfx::VoiceMaleDeath);
    CHECK(game::heroVoice(game::Sex::Female, game::HeroVoice::Pain) == Sfx::VoiceFemalePain);
    CHECK(game::foeVoicePitch(game::EnemyRank::Boss) < game::foeVoicePitch(game::EnemyRank::Common));
}

TEST("Musik: jeder Bezirk hat sein Stueck, bei Nacht ein anderes als am Tag") {
    using game::MapId;
    using game::MusicMood;
    const auto moodIn = [](MapId map, bool night) {
        game::MusicDirector director;
        game::MusicSituation now;
        now.map = map, now.night = night;
        director.update(now, 0.1f);
        return director.mood();
    };
    std::set<MusicMood> byDay, byNight;
    for (int map = 0; map < game::MAP_COUNT; ++map) {
        byDay.insert(moodIn(MapId(map), false));
        byNight.insert(moodIn(MapId(map), true));
        CHECK(game::explores(moodIn(MapId(map), true)));
        CHECK_EQ(std::string(game::musicFile(moodIn(MapId(map), true))), std::string(game::musicFile(moodIn(MapId(map), false))) + "_nacht");
        CHECK(game::standInFor(moodIn(MapId(map), true)) == moodIn(MapId(map), false));
    }
    CHECK_EQ(int(byDay.size()), game::MAP_COUNT);
    CHECK_EQ(int(byNight.size()), game::MAP_COUNT);
    CHECK(int(MusicMood::Count) <= MusicPlayer::TRACKS);
}

TEST("Welt: jeder Bezirk hat eigene Geraeusche, Menschen verstummen beim Titanen") {
    using game::MapId;
    using game::WorldPhase;
    std::set<std::set<Sfx>> mixes;
    for (int map = 0; map < game::MAP_COUNT; ++map) {
        std::set<Sfx> mix;
        for (const game::WorldAccent& accent : game::worldAccents(MapId(map))) {
            mix.insert(accent.sound);
            CHECK(accent.shortestPause > 0 && accent.shortestPause < accent.longestPause);
            CHECK(accent.nearest > 0 && accent.nearest < accent.farthest);
            if (accent.madeByPeople) CHECK(!game::heardNow(accent, false, WorldPhase::Encounter));
            CHECK(game::heardNow(accent, false, WorldPhase::Normal) || game::heardNow(accent, true, WorldPhase::Normal));
        }
        CHECK(mix.size() >= 4);
        mixes.insert(mix);
    }
    CHECK_EQ(int(mixes.size()), game::MAP_COUNT);
}

TEST("Welt: Stimmengewirr waechst mit den Leuten, Voegel am Tag, Grillen nachts, Regen macht beide still") {
    CHECK_EQ(game::crowdLevel(1.0f), 0.0f);
    CHECK(game::crowdLevel(3.0f) < game::crowdLevel(6.0f));
    CHECK_EQ(game::crowdLevel(50.0f), 1.0f);
    CHECK_EQ(game::crowdShare(game::CROWD_METRES), 0.0f);
    game::Surroundings around;
    around.map = game::MapId::Aussenbezirk;
    CHECK(game::natureLevels(around).birds > 0 && game::natureLevels(around).crickets == 0);
    around.night = true;
    CHECK(game::natureLevels(around).birds == 0 && game::natureLevels(around).crickets > 0);
    around.rain = 1;
    CHECK_EQ(game::natureLevels(around).crickets, 0.0f);
    around.undercity = true, around.crowd = around.shore = 1;
    CHECK_EQ(game::natureLevels(around).murmur + game::natureLevels(around).waves, 0.0f);
}

TEST("Welt: Wellen sind am Ufer zu hoeren und verklingen landeinwaerts") {
    game::WaterMap sea;
    sea.build({{{0, 0, -100}, {0, 0, 100}, {200, 0, 0}}});
    const auto seabed = [](Vec2 at) { return at.x > 0 ? -3.0f : 2.0f; };
    const auto heardAt = [&](float x) { return game::shoreLevel(game::metresToWater(sea, {x, 0}, seabed)); };
    CHECK_EQ(heardAt(20), 1.0f);
    CHECK(heardAt(-3) > heardAt(-12));
    CHECK(heardAt(-12) > 0);
    CHECK_EQ(heardAt(-60), 0.0f);
    game::Surroundings sewer;
    sewer.map = game::MapId::DieTiefe, sewer.shore = 1;
    CHECK_EQ(game::natureLevels(sewer).waves, 0.0f);
    CHECK_EQ(game::shoreLevel(game::metresToWater(game::WaterMap{}, {0, 0}, seabed)), 0.0f);
}

TEST("Welt: die Stunde schlaegt viermal am Tag, auch um Mitternacht, nicht beim Laden") {
    CHECK(game::quarterOfDayPassed(5.99f, 6.01f));
    CHECK(game::quarterOfDayPassed(23.99f, 0.01f));
    CHECK(!game::quarterOfDayPassed(6.01f, 7.0f));
    CHECK(!game::quarterOfDayPassed(-1.0f, 9.5f));
    CHECK_EQ(game::hourCall(game::MapId::Atoxic).strikes, 0);
}

TEST("Audio: Stille verschluckt alles, danach kommt der Schlag sofort voll") {
    const SoundBank bank = buildSoundBank(3);
    Mixer mixer(&bank);
    mixer.setEnabled(true);
    PlayParams loop;
    loop.loop = true, loop.spatial = false;
    mixer.play(int(Sfx::LoopVent), {}, loop);
    const auto loudness = [&](float seconds) {
        std::vector<float> out(size_t(seconds * Mixer::RATE) * 2);
        mixer.render(out.data(), int(out.size() / 2));
        double sum = 0;
        for (size_t k = out.size() / 2; k < out.size(); ++k) sum += double(out[k]) * double(out[k]);
        return std::sqrt(sum / double(out.size() / 2));
    };
    const double before = loudness(0.5f);
    mixer.setSilence(1);
    CHECK(loudness(0.06f) < 0.1 * before);
    mixer.setSilence(0);
    CHECK(loudness(0.01f) > 0.6 * before);
}

TEST("Audio: der Boden bestimmt den Schritt, unbekannter Boden nimmt den ueblichen") {
    using game::FloorKind;
    CHECK(game::floorKindOf("cobble_dark") == FloorKind::Stone);
    CHECK(game::floorKindOf("planks") == FloorKind::Wood);
    CHECK(game::floorKindOf("iron_rust") == FloorKind::Metal);
    CHECK(game::floorKindOf("water") == FloorKind::Water);
    CHECK(game::floorKindOf("lamp_glow") == FloorKind::Glass);
    CHECK(game::floorKindOf("c_placeholder") == FloorKind::Unknown);
    CHECK(game::stepSound(FloorKind::Glass, FloorKind::Stone) == Sfx::StepCobble);
    CHECK(game::stepSound(FloorKind::Wood, FloorKind::Stone) == Sfx::StepWood);
    CHECK(game::stepSound(FloorKind::Unknown, FloorKind::Stone) == Sfx::StepCobble);
    CHECK(game::stepSound(FloorKind::Unknown, FloorKind::Grass) == Sfx::StepGrass);
}

TEST("Audio: der oberste bekannte Boden zaehlt, Platzhalter werden durchschaut") {
    const auto plate = [](float y) {
        MeshData mesh;
        for (const Vec3 p : {Vec3{-1, y, -1}, Vec3{-1, y, 1}, Vec3{1, y, -1}, Vec3{1, y, 1}}) {
            MeshVertex v{};
            v.px = p.x, v.py = p.y, v.pz = p.z;
            mesh.vertices.push_back(v);
        }
        mesh.indices = {0, 1, 2, 2, 1, 3};
        return mesh;
    };
    constexpr uint8_t STONE = 1, WOOD = 3, WATER = 6;
    MeshCollisionBvh boards;
    boards.addMesh(plate(0.1f), Mat4{}, COL_WALKABLE, WOOD);
    boards.build();
    MeshCollisionBvh world;
    world.addMesh(plate(0.0f), Mat4{}, COL_WALKABLE, STONE);
    world.addMesh(plate(0.2f), Mat4{}, COL_WALKABLE);
    world.addMesh(plate(2.0f), Mat4{}, COL_WALKABLE, WATER);
    CHECK(world.addInstance(&boards, Mat4::translate({5, 0, 0})));
    CHECK(world.addInstance(&boards, Mat4::translate({0, 1, 0})));
    world.build();
    CHECK_EQ(int(world.floorMaterial({0, 0.2f, 0}, 0.35f)), int(STONE));
    CHECK_EQ(int(world.floorMaterial({0, 1.1f, 0}, 0.35f)), int(WOOD));
    CHECK_EQ(int(world.floorMaterial({0, 2.0f, 0}, 0.35f)), int(WATER));
    CHECK_EQ(int(world.floorMaterial({5, 0.1f, 0}, 0.35f)), int(WOOD));
    CHECK_EQ(int(world.floorMaterial({9, 0, 0}, 0.35f)), int(UNKNOWN_MATERIAL));
}

TEST("Audio: am Ankunftspunkt jedes Stadtbezirks klingt der Boden nicht nach Gras") {
    for (const game::MapId id : {game::MapId::Innenstadt, game::MapId::Industriebezirk, game::MapId::Hafenviertel}) {
        const mmtest::LoadedMap& map = mmtest::loadedMap(id);
        const Vec3 feet{map.plan.spawn.x, map.plan.spawnY, map.plan.spawn.y};
        const auto floor = game::FloorKind(map.data.collision.floorMaterial(feet, 0.35f));
        CHECK(floor != game::FloorKind::Unknown);
        CHECK(floor != game::FloorKind::Grass);
    }
}

TEST("Audio: Vorwarnungen unterscheiden sich nach der Art der Gegnerfaehigkeit") {
    using game::EnemyAbilityKind;
    std::vector<Sfx> heard;
    for (const EnemyAbilityKind kind : {EnemyAbilityKind::Area, EnemyAbilityKind::Charge, EnemyAbilityKind::Leap, EnemyAbilityKind::Trap, EnemyAbilityKind::Blink,
                                        EnemyAbilityKind::Summon, EnemyAbilityKind::Barrage, EnemyAbilityKind::Rally, EnemyAbilityKind::Mend}) {
        Sfx sound;
        CHECK(game::enemyWarning(kind, sound));
        CHECK(std::find(heard.begin(), heard.end(), sound) == heard.end());
        heard.push_back(sound);
    }
    Sfx none;
    CHECK(!game::enemyWarning(EnemyAbilityKind::Strike, none));
    CHECK(game::enemyLanding(EnemyAbilityKind::Blink) != game::enemyLanding(EnemyAbilityKind::Leap));
}

TEST("Audio: eine abgebrochene Ansage gilt als unterbrochen, eine ausgelaufene nicht") {
    for (const float shown : {0.4f, 1.45f}) {
        game::TelegraphWatch watch;
        std::vector<game::Telegraph> zones(1);
        zones[0].windup = 1.5f;
        const auto start = [](const game::Telegraph&) { return uint32_t(0); };
        int interrupted = 0;
        const auto end = [&](const game::TelegraphWatch::Item& zone) { interrupted += zone.interrupted(); };
        watch.update(zones, start, end);
        zones[0].time = shown;
        watch.update(zones, start, end);
        watch.update({}, start, end);
        CHECK_EQ(interrupted, shown < 1.0f ? 1 : 0);
    }
}

TEST("Audio: Belohnungen und Ereignisse sind zu hoeren, reine Zaehler nicht") {
    using Notice = game::RewardNotice;
    game::RewardCue cue;
    for (const Notice::Kind kind : {Notice::Coins, Notice::Item, Notice::Material, Notice::Legendary, Notice::LevelUp, Notice::QuestStarted, Notice::QuestDone,
                                    Notice::EventStarted, Notice::EventDone, Notice::EventFailed, Notice::DistrictWon, Notice::DistrictLost}) {
        CHECK(game::rewardCue(kind, cue));
        CHECK(cue.gain > 0);
    }
    CHECK(!game::rewardCue(Notice::Experience, cue));
    CHECK(!game::rewardCue(Notice::QuestProgress, cue));
}

TEST("Audio: eine Kehle spricht nicht zweimal zugleich") {
    game::VoiceGate gate;
    CHECK(gate.speak(7, 1.0f));
    CHECK(!gate.speak(7, 1.0f));
    CHECK(gate.speak(8, 1.0f));
    gate.hush(7);
    CHECK(gate.speak(7, 1.0f));
    gate.update(1.1f);
    CHECK(gate.speak(7, 1.0f) && gate.speak(8, 1.0f));
}

TEST("Musik: Stimmung folgt der Lage, kurze Kaempfe und Pausen wechseln sie nicht") {
    using game::MusicMood;
    game::MusicDirector d;
    game::MusicSituation calm, fight, boss, titan;
    fight.fighting = boss.fighting = boss.boss = titan.titan = true;
    auto run = [&](const game::MusicSituation& s, float seconds) {
        for (float t = 0; t < seconds; t += 0.05f) d.update(s, 0.05f);
        return d.mood();
    };
    CHECK(run(calm, 0.1f) == MusicMood::DayInnenstadt);
    CHECK(run(fight, 1.0f) == MusicMood::DayInnenstadt);
    CHECK(run(calm, 0.5f) == MusicMood::DayInnenstadt);
    CHECK(run(fight, 2.0f) == MusicMood::Combat);
    CHECK(d.fadeSeconds() < 2.0f);
    CHECK(run(calm, 4.0f) == MusicMood::Combat);
    CHECK(run(fight, 0.2f) == MusicMood::Combat);
    CHECK(run(boss, 0.1f) == MusicMood::Boss);
    CHECK(run(titan, 0.1f) == MusicMood::ThemeInnenstadt);
    titan.titanFinale = true;
    CHECK(run(titan, 0.1f) == MusicMood::FinaleInnenstadt);
    CHECK(run(calm, 6.0f) == MusicMood::FinaleInnenstadt);
    CHECK(run(calm, 2.0f) == MusicMood::DayInnenstadt);
}

TEST("Musik: jeder Titan hat sein eigenes Thema und eins fuer den letzten Abschnitt, notfalls spielt das gemeinsame") {
    using game::MusicMood;
    std::set<std::string> themes;
    for (int map = 0; map < game::MAP_COUNT; ++map) {
        const MusicMood theme = game::titanTheme(game::MapId(map), false), finale = game::titanTheme(game::MapId(map), true);
        themes.insert({game::musicFile(theme), game::musicFile(finale)});
        CHECK_EQ(std::string(game::musicFile(finale)), std::string(game::musicFile(theme)) + "_finale");
        CHECK(game::standInFor(finale) == theme);
        CHECK(game::standInFor(theme) == MusicMood::Titan);
    }
    CHECK_EQ(int(themes.size()), 2 * game::MAP_COUNT);
    CHECK(game::standInFor(MusicMood::Boss) == MusicMood::Boss);
}

TEST("Musik: jede Stimmung hat ein Stueck, das sich lueckenlos wiederholt") {
    for (int mood = 0; mood < int(game::MusicMood::Count); ++mood) {
        std::string error;
        const std::unique_ptr<MusicTrack> track = MusicTrack::load(std::string(MM_MUSIC_DIR) + "/" + game::musicFile(game::MusicMood(mood)) + ".ogg", error);
        const bool replaced = game::standInFor(game::MusicMood(mood)) != game::MusicMood(mood);
        CHECK(track != nullptr || replaced);
        if (!track) continue;
        const size_t frames = size_t(track->lengthInFrames()), around = size_t(Mixer::RATE) / 10;
        CHECK(frames > size_t(60 * Mixer::RATE));
        std::vector<float> x(2 * (frames + around));
        track->read(x.data(), int(frames + around));
        std::vector<float> again(2 * around);
        track->rewind();
        track->read(again.data(), int(around));
        float peak = 0, steepest = 0, difference = 0;
        for (float v : x) peak = std::max(peak, std::abs(v));
        for (size_t i = frames - around; i + 1 < frames + around; ++i)
            if (i + 1 != frames) steepest = std::max(steepest, std::abs(x[2 * i + 2] - x[2 * i]));
        for (size_t i = 0; i < 2 * around; ++i) difference = std::max(difference, std::abs(x[2 * frames + i] - again[i]));
        CHECK(peak > 0.2f && peak <= 1.05f);
        CHECK(difference < 1e-5f);
        CHECK(std::abs(x[2 * frames] - x[2 * frames - 2]) <= steepest * 1.5f + 0.01f);
    }
}

TEST("Musik: Ueberblendung, Fortsetzung der Erkundung, Neubeginn des Kampfes, Budget im Tonfaden") {
    auto load = [](const char* name) {
        std::string error;
        return MusicTrack::load(std::string(MM_MUSIC_DIR) + "/" + name + ".ogg", error);
    };
    MusicPlayer player;
    player.setTrack(0, load("bezirk_aussenbezirk"), true);
    player.setTrack(1, load("music_combat"), false);
    std::vector<float> second(2 * size_t(Mixer::RATE)), firstFight, secondFight;
    player.mix(second.data(), Mixer::RATE);
    CHECK_EQ(loudnessOf(second), 0.0);
    player.play(0, 0.5f);
    player.mix(second.data(), Mixer::RATE);
    CHECK_NEAR(player.level(0), 1.0, 1e-4);
    const std::vector<float> opening = second;
    player.play(1, 0.5f);
    player.mix(second.data(), Mixer::RATE / 4);
    CHECK_NEAR(player.level(0), 0.5, 0.01);
    CHECK_NEAR(player.level(1), 0.5, 0.01);
    player.mix(second.data(), Mixer::RATE);
    CHECK_EQ(player.level(0), 0.0f);
    player.play(MusicPlayer::SILENCE, 0.5f);
    player.mix(second.data(), Mixer::RATE);
    player.play(1, 0.01f);
    firstFight.resize(second.size());
    player.mix(firstFight.data(), Mixer::RATE);
    player.play(0, 0.01f);
    player.mix(second.data(), Mixer::RATE);
    CHECK(second != opening);
    player.play(1, 0.01f);
    secondFight.resize(second.size());
    const auto started = std::chrono::steady_clock::now();
    player.mix(secondFight.data(), Mixer::RATE);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    CHECK(energy(secondFight, 9600, 19200) > 0);
    CHECK_NEAR(energy(secondFight, 9600, 19200), energy(firstFight, 9600, 19200), 1e-3 * energy(firstFight, 9600, 19200));
    CHECK(seconds < 0.2);
}

namespace {
std::string transliterated(std::string words) {
    const std::pair<const char*, const char*> letters[] = {{"\u00e4", "ae"}, {"\u00f6", "oe"}, {"\u00fc", "ue"}, {"\u00c4", "Ae"}, {"\u00d6", "Oe"}, {"\u00dc", "Ue"}, {"\u00df", "ss"}};
    for (const auto& [umlaut, plain] : letters)
        for (size_t at; (at = words.find(umlaut)) != std::string::npos;) words.replace(at, std::strlen(umlaut), plain);
    return words;
}
}

TEST("Stimmen: jede Faehigkeit hat in beiden Geschlechtern ihren Ausruf, Buergerzeilen sagt die Stadt wirklich") {
    std::vector<std::string> problems;
    std::ifstream in(game::resolveAssetPath("voice/lines.json"), std::ios::binary);
    const game::VoiceCast cast = game::parseVoiceCast({std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()}, problems);
    CHECK(problems.empty());
    for (int c = 0; c < int(game::ClassId::Count); ++c) {
        const auto cls = game::ClassId(c);
        CHECK_EQ(std::count_if(cast.speakers.begin(), cast.speakers.end(), [&](const auto& s) { return s.cls == cls; }), 2);
        for (const game::SkillDef& skill : game::classDef(cls).skills)
            CHECK(std::any_of(cast.lines.begin(), cast.lines.end(), [&](const auto& l) { return l.cls == cls && l.id == skill.key; }));
    }
    const auto written = [&](const std::string& id) { return std::any_of(cast.lines.begin(), cast.lines.end(), [&](const auto& l) { return l.id == id; }); };
    for (int c = 0; c < int(game::ClassId::Count); ++c)
        for (int number = 0; number < game::STRIKE_LINES; ++number) CHECK(written(game::strikeLine(game::ClassId(c), number)));
    CHECK_EQ(game::strikeLine(game::ClassId::Klinge, 0), std::string("klinge_strike_1"));
    for (int c = 0; c < int(game::ClassId::Count); ++c)
        for (const game::SkillDef& skill : game::classDef(game::ClassId(c)).skills)
            for (int direction = 0; direction < game::EVOLUTION_DIRECTIONS; ++direction) CHECK(written(game::pathLine(skill.key, direction)));
    CHECK_EQ(game::pathLine("lantern_pulse", 0), std::string("lantern_pulse.blood"));
    for (const char* moment : {game::SWAP_LINE, game::SHATTER_LINE, game::PARRY_LINE}) CHECK(written(moment));
    const std::vector<std::string> said = game::npcBarkTexts();
    for (const game::VoiceLine& line : cast.lines) {
        CHECK_EQ(transliterated(line.spoken), line.text);
        if (line.townsfolk) CHECK(std::find(said.begin(), said.end(), line.text) != said.end());
    }
}

TEST("Stimmen: nur aufgenommene Zeilen werden gesprochen, jede von der richtigen Stimme") {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "mm_stimmen_test";
    std::filesystem::create_directories(dir / "klinge_w");
    std::filesystem::create_directories(dir / "buerger_2");
    const std::vector<float> second(size_t(Mixer::RATE), 0.2f);
    CHECK(writeWav((dir / "klinge_w" / "shadowstep_0.wav").string(), second, 1, Mixer::RATE));
    CHECK(writeWav((dir / "klinge_w" / "shadowstep_1.wav").string(), second, 1, Mixer::RATE));
    CHECK(writeWav((dir / "buerger_2" / "gruss_moin_0.wav").string(), second, 1, Mixer::RATE));
    SoundBank bank;
    bank.sounds.resize(size_t(Sfx::Count));
    game::VoiceLibrary voices;
    voices.load(game::voiceCast(), dir.string(), bank);
    std::filesystem::remove_all(dir);
    CHECK_EQ(voices.recordedLines(), 2);
    const auto shout = voices.heroLine(game::ClassId::Klinge, game::Sex::Female, "shadowstep");
    CHECK(shout.has_value());
    CHECK(shout && shout->sound >= int(Sfx::Count) && bank.sounds[size_t(shout->sound)].size() == 2);
    CHECK(shout && std::abs(shout->seconds - 1.0f) < 0.01f);
    CHECK(!voices.heroLine(game::ClassId::Klinge, game::Sex::Male, "shadowstep"));
    CHECK(!voices.heroLine(game::ClassId::Klinge, game::Sex::Female, "twin_arc"));
    const auto adult = [](game::Sex sex, bool elder) { return game::TownVoice{game::Townsfolk::Adult, sex, elder}; };
    CHECK(voices.townLine(adult(game::Sex::Male, true), "Moin.").has_value());
    CHECK(!voices.townLine(adult(game::Sex::Male, false), "Moin."));
    CHECK(!voices.townLine(adult(game::Sex::Male, true), "Guten Tag."));
    CHECK(!voices.townLine({game::Townsfolk::Child, game::Sex::Male, false}, "Moin."));
}

TEST("Stimmen: jeder Bewohner hat fuer alles, was er sagen kann, eine Stimmzeile und jede davon ist aufgenommen") {
    const game::VoiceCast& cast = game::voiceCast();
    const std::filesystem::path voices = game::resolveAssetDir("voice");
    using game::NpcRole;
    using game::Sex;
    using game::Townsfolk;
    const auto voicesOf = [](NpcRole role) {
        std::vector<game::TownVoice> all;
        for (const Sex sex : {Sex::Female, Sex::Male}) {
            if (role == NpcRole::Porter) return std::vector<game::TownVoice>{{Townsfolk::Porter, sex, false}};
            if (role == NpcRole::Urchin) all.push_back({Townsfolk::Child, sex, false});
            else all.push_back({Townsfolk::Adult, sex, false});
            if (role != NpcRole::Urchin && role != NpcRole::Guard) all.push_back({Townsfolk::Adult, sex, true});
        }
        return all;
    };
    std::set<std::string> silent;
    for (int r = 0; r < int(NpcRole::Count); ++r)
        for (const std::string& text : game::npcBarkTexts(NpcRole(r)))
            for (const game::TownVoice& voice : voicesOf(NpcRole(r))) {
                const bool heard = std::any_of(cast.speakers.begin(), cast.speakers.end(), [&](const auto& s) {
                    return game::soundsLike(s, voice) && std::any_of(cast.lines.begin(), cast.lines.end(), [&](const auto& l) { return l.townsfolk && l.text == text && game::canSay(s, l); });
                });
                if (!heard) silent.insert("ohne Stimmzeile: " + text);
            }
    for (const game::VoiceLine& line : cast.lines)
        for (const game::VoiceSpeaker& speaker : cast.speakers) {
            if (!line.townsfolk || !game::canSay(speaker, line)) continue;
            const std::string stem = (voices / speaker.id / line.id).string() + "_0";
            if (!std::filesystem::exists(stem + ".ogg") && !std::filesystem::exists(stem + ".wav")) silent.insert("ohne Aufnahme: " + speaker.id + "/" + line.id);
        }
    for (const std::string& what : silent) std::printf("%s\n", what.c_str());
    CHECK(silent.empty());
}

TEST("Stimmen: fehlerhafte Zeilen werden mit Fundstelle abgelehnt") {
    std::vector<std::string> problems;
    game::parseVoiceCast(R"({"speakers": [{"id": "a", "class": "koch", "sex": "male", "voice": "v", "sample": "s"}], "lines": [{"id": "x", "townsfolk": true, "text": "t"}]})", problems);
    CHECK_EQ(problems.size(), size_t(2));
}

TEST("Stimmen: niemand redet dem Helden hinein, ein Ultimate darf frueher rufen") {
    using game::Urgency;
    game::SpeechFloor floor;
    CHECK(floor.claim(Urgency::Chatter, 1.0f));
    CHECK(!floor.claim(Urgency::Chatter, 1.0f));
    CHECK(floor.claim(Urgency::Shout, 1.0f));
    CHECK(!floor.claim(Urgency::Ultimate, 1.0f));
    floor.update(1.1f);
    CHECK(!floor.claim(Urgency::Shout, 1.0f));
    CHECK(floor.claim(Urgency::Ultimate, 1.0f));
    floor.update(0.5f);
    floor.heroFallsSilent();
    floor.update(3.1f);
    CHECK(floor.claim(Urgency::Chatter, 1.0f));
    CHECK(!floor.claim(Urgency::Shout, 1.0f));
    floor.update(game::SpeechFloor::SHOUT_PAUSE);
    CHECK(!floor.claim(Urgency::Strike, 1.0f));
    CHECK(floor.claim(Urgency::Shout, 1.0f));
    floor.update(1.0f + game::SpeechFloor::STRIKE_PAUSE);
    CHECK(floor.claim(Urgency::Strike, 1.0f));
    floor.update(1.1f);
    CHECK(!floor.claim(Urgency::Strike, 1.0f));
    CHECK(floor.claim(Urgency::Shout, 1.0f));
}

namespace {
std::set<std::string> writtenIds(const std::vector<const char*>& endings, const std::string& stem) {
    std::set<std::string> ids;
    for (const char* ending : endings) ids.insert(*ending == '_' || !*ending ? stem + ending : stem + "." + ending);
    return ids;
}
}

TEST("Stimmen: Verteidiger, Gegner und Titanen haben fuer alles, was sie tun, Worte und nichts darueber hinaus") {
    const game::VoiceCast& cast = game::voiceCast();
    std::set<std::string> needed;
    const auto line = [&](const std::string& id) {
        const auto found = std::find_if(cast.lines.begin(), cast.lines.end(), [&](const auto& l) { return l.id == id; });
        return found == cast.lines.end() ? nullptr : &*found;
    };
    for (const game::AllyUnit& unit : game::allyCatalog().units) {
        for (size_t k = 0; k < unit.barks.size(); ++k) {
            const std::string id = unit.id + ".bark_" + std::to_string(k + 1);
            needed.insert(id);
            CHECK(line(id) && line(id)->text == unit.barks[k]);
        }
        for (const game::AllyAbility& ability : unit.abilities) needed.insert(unit.id + "." + ability.id);
    }
    const game::EnemyCatalog& enemies = game::enemyCatalog();
    for (const game::EnemyFaction& faction : enemies.factions)
        needed.merge(writtenIds({"engage_1", "engage_2", "engage_3", "engage_4", "triumph_1", "triumph_2", "fear_1", "fear_2"}, faction.id));
    for (const game::EnemyDef& enemy : enemies.enemies)
        for (size_t k = 1; k < enemy.abilities.size(); ++k) {
            needed.insert(enemy.id + "." + enemy.abilities[k].id);
            if (enemy.rank == game::EnemyRank::Boss) needed.insert(enemy.id + "." + enemy.abilities[k].id + "_2");
        }
    for (const game::EnemyDef& enemy : enemies.enemies)
        if (enemy.rank == game::EnemyRank::Boss)
            needed.merge(writtenIds({"intro", "taunt_1", "taunt_2", "taunt_3", "taunt_4", "rage_1", "rage_2", "triumph_1", "triumph_2", "dying", "effort", "pain", "death"}, enemy.id));
    std::vector<std::string> problems;
    const game::DistrictCatalog districts = game::loadDistrictCatalog(game::resolveAssetDir("districts"), enemies, problems);
    CHECK(!districts.districts.empty());
    for (const game::DistrictDef& district : districts.districts) {
        const std::string& titan = district.colossus.id;
        needed.merge(writtenIds({"omen", "wake", "stage_2", "stage_3", "ritual", "ritual_broken", "part", "stagger", "march", "taunt_1", "taunt_2", "taunt_3", "hero_down_1", "hero_down_2", "finale", "dying", "triumph",
                                "kneel_1", "kneel_2", "rise_1", "trial_1", "trial_2", "trial_lost_1", "trial_won_1", "leave_1", "leave_2"}, titan));
        needed.merge(writtenIds({"taunt_4", "taunt_5", "taunt_6", "taunt_7", "taunt_8", "hero_down_3", "hero_down_4", "kneel_3", "rise_2", "trial_3", "trial_lost_2", "trial_won_2", "leave_3",
                                "part_2", "stagger_2", "march_2", "roar", "pain"}, titan));
        for (size_t k = 0; k < district.colossus.attacks.size(); ++k) {
            const game::ColossalAttackDef& attack = district.colossus.attacks[k];
            const bool footstep = attack.pattern == game::ColossalPattern::Stomp || int(k) == district.colossus.wake;
            if (!footstep) needed.merge(writtenIds({"", "_2"}, titan + ".attack_" + attack.id));
        }
    }
    int missing = 0;
    for (const std::string& id : needed)
        if (!line(id)) std::printf("fehlt: %s\n", id.c_str()), ++missing;
    CHECK_EQ(missing, 0);
    for (const game::VoiceLine& l : cast.lines) {
        if (l.speakers.empty() || l.townsfolk) continue;
        if (!needed.count(l.id)) std::printf("wird nie gesagt: %s\n", l.id.c_str());
        CHECK(needed.count(l.id) == 1);
        for (const std::string& speaker : l.speakers) CHECK(std::any_of(cast.speakers.begin(), cast.speakers.end(), [&](const auto& s) { return s.cast && s.id == speaker; }));
    }
}

TEST("Stimmen: Helden haben je Faehigkeit drei Ausrufe und Worte fuer jeden Augenblick") {
    const game::VoiceCast& cast = game::voiceCast();
    using game::HeroMoment;
    for (int c = 0; c < int(game::ClassId::Count); ++c) {
        const auto cls = game::ClassId(c);
        const auto says = [&](const std::string& id) { return std::any_of(cast.lines.begin(), cast.lines.end(), [&](const auto& l) { return l.cls == cls && l.id == id; }); };
        for (const game::SkillDef& skill : game::classDef(cls).skills)
            for (int number = 0; number <= game::VARIANTS; ++number) CHECK(says(game::variantLine(skill.key, number)));
        for (const HeroMoment moment : {HeroMoment::Hurt, HeroMoment::Spree, HeroMoment::Dodge, HeroMoment::Fallen, HeroMoment::Titan, HeroMoment::Victory})
            for (int number = 0; number < game::momentLines(moment); ++number) CHECK(says(game::momentLine(cls, moment, number)));
        for (const game::HeroVoice cry : {game::HeroVoice::Effort, game::HeroVoice::Shout, game::HeroVoice::Pain, game::HeroVoice::Death}) CHECK(says(game::cryLine(cls, cry)));
        for (const game::Sex sex : {game::Sex::Female, game::Sex::Male})
            for (int number = 0; number < game::TEASE_LINES; ++number) CHECK(says(game::teaseLine(cls, sex, number)));
    }
}

TEST("Stimmen: ein Titan faellt jedem ins Wort, nur ein Ultimate ruft dazwischen") {
    using game::Urgency;
    game::SpeechFloor floor;
    CHECK(floor.claim(Urgency::Foe, 1.0f));
    CHECK(!floor.claim(Urgency::Foe, 1.0f));
    CHECK(floor.claim(Urgency::Ally, 1.0f));
    CHECK(floor.claim(Urgency::Titan, 2.0f));
    CHECK(!floor.claim(Urgency::Shout, 1.0f));
    CHECK(!floor.claim(Urgency::Chatter, 1.0f));
    CHECK(floor.claim(Urgency::Ultimate, 1.0f));
    CHECK(!floor.claim(Urgency::Titan, 1.0f));
    CHECK(floor.claim(Urgency::TitanDecree, 3.0f));
    floor.update(4.1f);
    CHECK(floor.claim(Urgency::Shout, 1.0f));
    floor.update(1.1f);
    CHECK(!floor.claim(Urgency::Titan, 1.0f));
    floor.update(game::SpeechFloor::TITAN_PAUSE);
    CHECK(floor.claim(Urgency::Titan, 1.0f));
    CHECK(!floor.claim(Urgency::Foe, 1.0f));
}

TEST("Titanrede: vom Vorzeichen bis zum Sturz sagt er zu jedem Wendepunkt das Passende, genau einmal") {
    game::TitanSpeech speech;
    game::TitanMoment now;
    const auto hears = [&](float dt = 0.1f) {
        const auto words = speech.hear(now, dt);
        return words ? words->moment : std::string();
    };
    CHECK_EQ(hears(), std::string());
    now.gathering = true;
    CHECK_EQ(hears(), std::string("omen"));
    CHECK_EQ(hears(), std::string());
    now.gathering = false, now.body = 7;
    CHECK_EQ(hears(), std::string("wake"));
    now.attack = "entladung", now.attackShown = 3;
    CHECK_EQ(hears(), std::string("attack_entladung"));
    now.attackShown = 2;
    CHECK_EQ(hears(), std::string());
    now.stage = 1;
    CHECK_EQ(hears(), std::string("stage_2"));
    now.ritual = true;
    CHECK_EQ(hears(), std::string("ritual"));
    now.ritual = false, now.staggered = true;
    CHECK_EQ(hears(), std::string("ritual_broken"));
    now.fallenHeroes = 1;
    CHECK_EQ(hears(), std::string("hero_down_1"));
    CHECK_EQ(hears(game::TitanSpeech::TAUNT_AFTER), std::string("taunt_1"));
    CHECK_EQ(hears(game::TitanSpeech::TAUNT_AFTER), std::string("taunt_2"));
    CHECK_EQ(hears(game::TitanSpeech::TAUNT_AFTER), std::string("roar"));
    CHECK_EQ(hears(game::TitanSpeech::TAUNT_AFTER), std::string("taunt_3"));
    now.attackShown = 4;
    CHECK_EQ(hears(), std::string("attack_entladung_2"));
    now.finale = true;
    CHECK_EQ(hears(), std::string("finale"));
    now.dying = true;
    CHECK_EQ(hears(), std::string("dying"));
    CHECK_EQ(hears(game::TitanSpeech::TAUNT_AFTER), std::string());
}

TEST("Bossrede: Vorstellung, Wut, Triumph und Drohungen, jede zu ihrer Zeit") {
    game::BossSpeech speech;
    game::BossMoment now;
    const auto hears = [&](float dt = 0.1f) {
        const auto words = speech.hear(now, dt);
        return words ? words->moment : std::string();
    };
    CHECK_EQ(hears(), std::string());
    now.body = 5;
    CHECK_EQ(hears(game::BossSpeech::TAUNT_AFTER), std::string());
    now.presenting = true;
    CHECK_EQ(hears(), std::string("intro"));
    now.presenting = false, now.fighting = true;
    CHECK_EQ(hears(), std::string());
    now.phase = 1;
    CHECK_EQ(hears(), std::string("rage_1"));
    now.fallenHeroes = 1;
    CHECK_EQ(hears(), std::string("triumph_1"));
    CHECK_EQ(hears(game::BossSpeech::TAUNT_AFTER), std::string("taunt_1"));
    CHECK_EQ(hears(), std::string());
    CHECK_EQ(hears(game::BossSpeech::TAUNT_AFTER), std::string("taunt_2"));
    now.body = 6, now.phase = 0;
    CHECK_EQ(hears(), std::string("intro"));
}

TEST("Bossrede: wer mitten im Kampf dazukommt, hoert keine alten Worte") {
    game::BossSpeech speech;
    game::BossMoment now;
    now.body = 5, now.phase = 2, now.fallenHeroes = 1;
    CHECK(!speech.hear(now, 0.1f));
}

TEST("Stimmen: Sprueche sagt nur, zu wem sie geschrieben sind, Schreie haben keine Worte") {
    game::VoiceSpeaker woman, man;
    woman.cls = man.cls = game::ClassId::Klinge;
    woman.sex = game::Sex::Female, man.sex = game::Sex::Male;
    game::VoiceLine line;
    line.cls = game::ClassId::Klinge;
    CHECK(game::canSay(woman, line) && game::canSay(man, line));
    line.sex = game::Sex::Female;
    CHECK(game::canSay(woman, line) && !game::canSay(man, line));
    CHECK_EQ(game::pathLine("shadowstep", 3), std::string("shadowstep.shadow"));
    CHECK_EQ(game::pathLine("shadowstep", -1), std::string("shadowstep"));
}

TEST("Titanrede: Knien, Aufstehen, Pruefung und Aufbruch haben eigene Worte, abwechselnd und genau einmal") {
    game::TitanSpeech speech;
    game::TitanMoment now;
    now.body = 7;
    speech.hear(now, 0.1f);
    const auto hears = [&] {
        const std::optional<game::TitanWords> words = speech.hear(now, 0.1f);
        return words ? words->moment : std::string();
    };
    now.kneeling = true;
    CHECK_EQ(hears(), std::string("kneel_1"));
    CHECK_EQ(hears(), std::string());
    now.kneeling = false;
    CHECK_EQ(hears(), std::string("rise_1"));
    now.kneeling = true;
    CHECK_EQ(hears(), std::string("kneel_2"));
    now.kneeling = false;
    hears();
    now.trial = true;
    CHECK_EQ(hears(), std::string("trial_1"));
    now.trial = false, now.trialResult = game::TitanTrial::HeroesPrevailed;
    CHECK_EQ(hears(), std::string("trial_lost_1"));
    CHECK_EQ(hears(), std::string());
    now.departing = true;
    CHECK_EQ(hears(), std::string("leave_1"));
    now.departing = false, now.trialResult = game::TitanTrial::Undecided;
    CHECK_EQ(hears(), std::string());
    now.trial = true;
    CHECK_EQ(hears(), std::string("trial_2"));
    now.trial = false, now.trialResult = game::TitanTrial::HeroesFailed;
    CHECK_EQ(hears(), std::string("trial_won_1"));
    now.departing = true;
    CHECK_EQ(hears(), std::string("leave_2"));
}

TEST("Audio: ein Titan geht hoerbar in die Knie, steht auf, und jede Pruefung klingt nach ihrem Ausgang") {
    game::TitanMoment before;
    before.body = 7;
    game::TitanMoment now = before;
    now.kneeling = true;
    CHECK(game::titanEventSounds(before, now) == std::vector<Sfx>{Sfx::TitanKneel});
    CHECK(game::titanEventSounds(now, before) == std::vector<Sfx>{Sfx::TitanRise});
    now.trialResult = game::TitanTrial::HeroesPrevailed;
    CHECK(game::titanEventSounds(before, now) == (std::vector<Sfx>{Sfx::TitanKneel, Sfx::TrialSuccess}));
    now.kneeling = false, now.trialResult = game::TitanTrial::HeroesFailed;
    CHECK(game::titanEventSounds(before, now) == std::vector<Sfx>{Sfx::TrialFailure});
    CHECK(game::titanEventSounds(game::TitanMoment{}, now).empty());
}

TEST("Titanrede: wer mitten in den Kampf kommt, hoert keine alten Ansagen") {
    game::TitanSpeech speech;
    game::TitanMoment now;
    now.body = 3, now.stage = 2, now.finale = true, now.brokenParts = 2;
    CHECK(!speech.hear(now, 0.1f));
    CHECK(!speech.hear(now, 0.1f));
}

TEST("Stimmen: Aufnahmen als Ogg werden gelesen, fehlende und kaputte Dateien nicht") {
    SoundBuffer spoken;
    CHECK(readOgg(game::resolveAssetPath("voice/klinge_w/shadowstep_3_0.ogg"), spoken));
    CHECK(spoken.size() > size_t(Mixer::RATE) / 2);
    CHECK(std::any_of(spoken.pcm.begin(), spoken.pcm.end(), [](int16_t sample) { return std::abs(int(sample)) > 3000; }));
    CHECK(!readOgg("gibt_es_nicht.ogg", spoken));
    CHECK(!readOgg(game::resolveAssetPath("voice/lines.json"), spoken));
}
