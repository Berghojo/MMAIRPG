#include "engine/audio/wav.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "engine/audio/mixer.hpp"

namespace mm {

namespace {
uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
}  // namespace

bool readWav(const std::string& path, std::vector<float>& out, std::string& err) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return err = "fehlt", false;
    std::vector<uint8_t> d;
    uint8_t buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) d.insert(d.end(), buf, buf + n);
    std::fclose(f);
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4)) return err = "kein WAVE", false;
    int format = 0, channels = 0, bits = 0;
    uint32_t rate = 0;
    const uint8_t* data = nullptr;
    size_t dataLen = 0;
    for (size_t p = 12; p + 8 <= d.size();) {
        const uint32_t len = le32(&d[p + 4]);
        const size_t body = p + 8, avail = std::min<size_t>(len, d.size() - body);
        if (!std::memcmp(&d[p], "fmt ", 4) && avail >= 16) {
            format = le16(&d[body]);
            channels = le16(&d[body + 2]);
            rate = le32(&d[body + 4]);
            bits = le16(&d[body + 14]);
            if (format == 0xFFFE && avail >= 26) format = le16(&d[body + 24]);  // WAVE_FORMAT_EXTENSIBLE: sub-format
        } else if (!std::memcmp(&d[p], "data", 4)) {
            data = &d[body];
            dataLen = avail;
        }
        p = body + len + (len & 1);
    }
    const bool pcm = format == 1 && (bits == 16 || bits == 24), flt = format == 3 && bits == 32;
    if (!data || channels < 1 || rate < 8000 || rate > 192000 || !(pcm || flt)) return err = "Format nicht unterstuetzt", false;
    const size_t bytes = size_t(bits / 8), frames = dataLen / (bytes * size_t(channels));
    if (frames < 2) return err = "leer", false;
    std::vector<float> mono(frames);
    for (size_t i = 0; i < frames; ++i) {
        float sum = 0;
        for (int c = 0; c < channels; ++c) {
            const uint8_t* s = data + (i * size_t(channels) + size_t(c)) * bytes;
            if (flt) {
                float v;
                std::memcpy(&v, s, 4);
                sum += std::isfinite(v) ? v : 0.0f;
            } else if (bits == 16) {
                sum += float(int16_t(le16(s))) / 32768.0f;
            } else {
                sum += float(int32_t(uint32_t(s[0]) << 8 | uint32_t(s[1]) << 16 | uint32_t(s[2]) << 24) >> 8) / 8388608.0f;
            }
        }
        mono[i] = sum / float(channels);
    }
    if (int(rate) == Mixer::RATE) {
        out = std::move(mono);
    } else {  // linear resampling (recordings are band-limited well below the new Nyquist in practice)
        const double step = double(rate) / Mixer::RATE;
        out.resize(size_t(double(frames - 1) / step) + 1);
        for (size_t i = 0; i < out.size(); ++i) {
            const double x = double(i) * step;
            const size_t i0 = std::min(size_t(x), frames - 1), i1 = std::min(i0 + 1, frames - 1);
            const float fr = float(x - double(i0));
            out[i] = mono[i0] + (mono[i1] - mono[i0]) * fr;
        }
    }
    return true;
}

bool writeWav(const std::string& path, const std::vector<float>& x, int channels, int rate) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    auto put32 = [&](uint32_t v) { const uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}; std::fwrite(b, 1, 4, f); };
    auto put16 = [&](uint16_t v) { const uint8_t b[2] = {uint8_t(v), uint8_t(v >> 8)}; std::fwrite(b, 1, 2, f); };
    const uint32_t bytes = uint32_t(x.size() * 2);
    std::fwrite("RIFF", 1, 4, f), put32(36 + bytes), std::fwrite("WAVEfmt ", 1, 8, f);
    put32(16), put16(1), put16(uint16_t(channels)), put32(uint32_t(rate));
    put32(uint32_t(rate * channels * 2)), put16(uint16_t(channels * 2)), put16(16);
    std::fwrite("data", 1, 4, f), put32(bytes);
    for (float s : x) put16(uint16_t(int16_t(std::lround(std::clamp(s, -1.0f, 1.0f) * 32767.0f))));
    return std::fclose(f) == 0;
}

}  // namespace mm
