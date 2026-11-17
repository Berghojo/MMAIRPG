// mm_audiorender --out <dir>: writes every procedural sound (all variations), a short combat mix, a class
// skill sequence and an ambience walk (open world -> city -> Undercity, with the environment reverb)
// through the mixer as 16-bit WAV files, for listening and offline analysis. No audio device needed.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "engine/audio/ambience.hpp"
#include "engine/audio/sounds.hpp"

namespace {
void put32(std::FILE* f, uint32_t v) { std::fwrite(&v, 4, 1, f); }
void put16(std::FILE* f, uint16_t v) { std::fwrite(&v, 2, 1, f); }
bool writeWav(const std::string& path, const std::vector<float>& x, int channels) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const uint32_t bytes = uint32_t(x.size() * 2);
    std::fwrite("RIFF", 1, 4, f), put32(f, 36 + bytes), std::fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16), put16(f, 1), put16(f, uint16_t(channels)), put32(f, mm::Mixer::RATE);
    put32(f, uint32_t(mm::Mixer::RATE * channels * 2)), put16(f, uint16_t(channels * 2)), put16(f, 16);
    std::fwrite("data", 1, 4, f), put32(f, bytes);
    for (float s : x) put16(f, uint16_t(int16_t(std::max(-1.0f, std::min(1.0f, s)) * 32767)));
    return std::fclose(f) == 0;
}
}  // namespace

int main(int argc, char** argv) {
    std::string out = "audio";
    for (int i = 1; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--out")) out = argv[++i];
    std::filesystem::create_directories(out);
    const mm::SoundBank bank = mm::buildSoundBank(1337);
    for (int s = 0; s < int(mm::Sfx::Count); ++s)
        for (size_t v = 0; v < bank.sounds[size_t(s)].size(); ++v)
            writeWav(out + "/" + mm::sfxName(mm::Sfx(s)) + "_" + std::to_string(v) + ".wav", bank.sounds[size_t(s)][v].toFloat(), 1);
    // a 4 s combat mix: footsteps walking past left to right, a three-hit combo in front, hits, a kill
    mm::Mixer mix(&bank);
    mix.setEnabled(true);
    mix.setListener({0, 1.6f, 0}, {0, 0, -1}, {0, 1, 0});
    std::vector<float> pcm(size_t(4 * mm::Mixer::RATE) * 2);
    const int chunk = 480;  // 10 ms
    for (int c = 0; c * chunk < int(pcm.size() / 2); ++c) {
        const float t = float(c) * 0.01f;
        if (c % 40 == 0) mix.play(int(mm::Sfx::StepCobble), {-6 + t * 3, 0, -3});
        if (c == 50 || c == 100 || c == 150) mix.play(int(mm::Sfx::Swing1) + (c / 50 - 1), {0, 1.2f, -1.5f});
        if (c == 62) mix.play(int(mm::Sfx::HitFlesh), {0, 1.2f, -2});
        if (c == 112) mix.play(int(mm::Sfx::HitMetal), {0.5f, 1.2f, -2});
        if (c == 165) mix.play(int(mm::Sfx::HitAutomaton), {0, 1.2f, -2}), mix.play(int(mm::Sfx::Kill), {0, 1, -2});
        if (c == 250) mix.play(int(mm::Sfx::Dodge), {0, 1, 0});
        if (c == 275) mix.play(int(mm::Sfx::DodgeAutomaton), {4, 1, -6});
        if (c % 45 == 10 && c > 200) mix.play(int(mm::Sfx::StepAutomaton), {4, 0, -6});
        if (c == 300) mix.play(int(mm::Sfx::Land), {0, 0, 0});
        mix.render(pcm.data() + size_t(c) * chunk * 2, chunk);
    }
    writeWav(out + "/mix_kampf.wav", pcm, 2);

    using mm::Sfx;
    auto at = [](float x, float z) { return mm::Vec3{x, 1.2f, z}; };
    // every class skill in turn (with the UI click), then an enemy and a boss wind-up, grenade fuse + blast
    {
        mm::Mixer m(&bank);
        m.setEnabled(true);
        m.setListener({0, 1.6f, 0}, {0, 0, -1}, {0, 1, 0});
        mm::PlayParams ui;
        ui.bus = mm::Bus::Ui;
        ui.spatial = false;
        const Sfx skills[] = {Sfx::SkTaunt, Sfx::SkGuard, Sfx::SkCharge, Sfx::SkVent, Sfx::SkHeal, Sfx::SkHealArea, Sfx::SkShot,
                              Sfx::SkLeap, Sfx::SkSpin, Sfx::SkBleed, Sfx::SkEmpower, Sfx::SkBackJump, Sfx::SkGrenadeThrow};
        std::vector<float> o(size_t(36 * mm::Mixer::RATE) * 2);
        mm::Mixer::Handle fuse = 0;
        for (int c = 0; c * chunk < int(o.size() / 2); ++c) {
            if (c % 200 == 20 && c / 200 < 13) {
                m.play(int(Sfx::UiSkill), {}, ui);
                m.play(int(skills[c / 200]), at(0, -2));
                if (c / 200 == 4) m.play(int(Sfx::HealTick), at(1, -3));
            }
            if (c == 13 * 200 + 20) {
                mm::PlayParams lp;
                lp.loop = true;
                fuse = m.play(int(Sfx::GrenadeFuse), at(2, -6), lp);
            }
            if (c == 13 * 200 + 220) m.stop(fuse), m.play(int(Sfx::GrenadeBlast), at(2, -6));
            if (c == 2900) m.play(int(Sfx::TelegraphWarn), at(-3, -6)), m.play(int(Sfx::UiDenied), {}, ui);
            if (c == 3100) m.play(int(Sfx::SkVent), at(-3, -6), {0.9f, 0.8f});
            if (c == 3250) m.play(int(Sfx::TelegraphBoss), at(0, -15));
            if (c == 3530) m.play(int(Sfx::Ricochet), at(4, -8)), m.play(int(Sfx::UiTarget), {}, ui);
            m.render(o.data() + size_t(c) * chunk * 2, chunk);
        }
        writeWav(out + "/mix_faehigkeiten.wav", o, 2);
    }
    // ambience walk: 6 s open world, 2 s crossfade into the city (6 s), 2 s crossfade into the Undercity
    // (8 s, vents, drips, a groan); the same steam-rifle shot in each place shows the reverb
    {
        mm::Mixer m(&bank);
        m.setEnabled(true);
        m.setListener({0, 1.6f, 0}, {0, 0, -1}, {0, 1, 0});
        mm::BedFader fader;
        const Sfx bedSfx[mm::BEDS] = {Sfx::LoopWorld, Sfx::LoopCity, Sfx::LoopUndercity};
        const float bedLevel[mm::BEDS] = {0.5f, 0.55f, 0.7f};
        mm::Mixer::Handle bed[mm::BEDS];
        for (size_t b = 0; b < mm::BEDS; ++b) {
            mm::PlayParams p;
            p.bus = mm::Bus::Ambience, p.spatial = false, p.loop = true, p.gain = 0, p.reverb = 0;
            bed[b] = m.play(int(bedSfx[b]), {}, p);
        }
        std::vector<float> o(size_t(22 * mm::Mixer::RATE) * 2);
        for (int c = 0; c * chunk < int(o.size() / 2); ++c) {
            const float t = float(c) * 0.01f;
            const mm::BedWeights target = t < 6 ? mm::bedTargets(false, 0) : t < 14 ? mm::bedTargets(false, 1) : mm::bedTargets(true, 0);
            fader.update(target, 0.01f);
            for (size_t b = 0; b < mm::BEDS; ++b) m.setGain(bed[b], fader.gain(mm::Bed(b)) * bedLevel[b]);
            const mm::ReverbSetting rv = mm::environmentReverb(fader.weights());
            m.setReverb(rv.wet, rv.room, rv.damp);
            if (c == 300 || c == 1100 || c == 1900) m.play(int(Sfx::SkShot), at(1, -3));
            if (c == 900) m.play(int(Sfx::AmbClank), {-12, 3, -15});
            if (c == 1400) {
                mm::PlayParams p;
                p.bus = mm::Bus::Ambience, p.loop = true, p.gain = 0.45f, p.minDist = 1.5f, p.maxDist = 20, p.reverb = 0.4f;
                m.play(int(Sfx::LoopVent), {-4, 1, -4}, p);
                p.pitch = 1.15f;
                m.play(int(Sfx::LoopVent), {9, 1, -9}, p);
            }
            if (c > 1450 && c % 130 == 0) m.play(int(Sfx::AmbDrip), {float(c % 7) - 3, 2, -6}, {0.45f, 1, mm::Bus::Ambience});
            if (c == 1700) m.play(int(Sfx::AmbGroan), {10, 2, -14}, {0.7f, 1, mm::Bus::Ambience});
            m.render(o.data() + size_t(c) * chunk * 2, chunk);
        }
        writeWav(out + "/mix_atmo.wav", o, 2);
    }
    std::printf("%zu Sounds, %.2f MB PCM -> %s\n", bank.sounds.size(), double(bank.bytes()) / 1e6, out.c_str());
    return 0;
}
