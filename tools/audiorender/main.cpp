// mm_audiorender --out <dir>: writes every procedural sound (all variations) and a short combat mix
// through the mixer as 16-bit WAV files, for listening and offline analysis. No audio device needed.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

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
            writeWav(out + "/" + mm::sfxName(mm::Sfx(s)) + "_" + std::to_string(v) + ".wav", bank.sounds[size_t(s)][v].pcm, 1);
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
        if (c % 45 == 10 && c > 200) mix.play(int(mm::Sfx::StepAutomaton), {4, 0, -6});
        if (c == 300) mix.play(int(mm::Sfx::Land), {0, 0, 0});
        mix.render(pcm.data() + size_t(c) * chunk * 2, chunk);
    }
    writeWav(out + "/mix_kampf.wav", pcm, 2);
    std::printf("%zu Sounds, %.2f MB PCM -> %s\n", bank.sounds.size(), double(bank.bytes()) / 1e6, out.c_str());
    return 0;
}
