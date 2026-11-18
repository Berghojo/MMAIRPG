#include "engine/render/scan_material.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace mm::scan {
namespace {
constexpr uint32_t VERSION = 1;
}

bool readScanLayer(const std::string& path, ScanLayer& out, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    char magic[4] = {};
    uint32_t hdr[3] = {};
    float tile = 0;
    f.read(magic, 4);
    f.read(reinterpret_cast<char*>(hdr), sizeof(hdr));
    f.read(reinterpret_cast<char*>(&tile), sizeof(tile));
    if (!f || std::memcmp(magic, "MMSC", 4) != 0 || hdr[0] != VERSION) {
        error = path + ": keine MMSC-Datei (Version 1)";
        return false;
    }
    const uint32_t size = hdr[1];
    if (size < 4 || size > 8192 || (size & (size - 1)) != 0) {
        error = path + ": ungueltige Groesse";
        return false;
    }
    ScanLayer l;
    l.size = int(size);
    l.normalDirectX = (hdr[2] & 1u) != 0;
    l.tileMetres = std::isfinite(tile) ? std::clamp(tile, 0.0f, 100.0f) : 0.0f;
    const size_t n = size_t(size) * size;
    std::vector<uint8_t>* planes[5] = {&l.albedo, &l.rough, &l.normal, &l.ao, &l.height};
    const size_t channels[5] = {3, 1, 3, 1, 1};
    for (int i = 0; i < 5; ++i) {
        planes[i]->resize(n * channels[i]);
        f.read(reinterpret_cast<char*>(planes[i]->data()), std::streamsize(planes[i]->size()));
    }
    if (!f) {
        error = path + ": Datei zu kurz";
        return false;
    }
    out = std::move(l);
    return true;
}

bool writeScanLayer(const std::string& path, const ScanLayer& l) {
    std::ofstream f(path, std::ios::binary);
    const uint32_t hdr[3] = {VERSION, uint32_t(l.size), l.normalDirectX ? 1u : 0u};
    f.write("MMSC", 4);
    f.write(reinterpret_cast<const char*>(hdr), sizeof(hdr));
    f.write(reinterpret_cast<const char*>(&l.tileMetres), sizeof(float));
    for (const std::vector<uint8_t>* p : {&l.albedo, &l.rough, &l.normal, &l.ao, &l.height})
        f.write(reinterpret_cast<const char*>(p->data()), std::streamsize(p->size()));
    return bool(f);
}

void directXToOpenGL(std::vector<uint8_t>& rgb) {
    for (size_t i = 1; i < rgb.size(); i += 3) rgb[i] = uint8_t(255 - rgb[i]);
}

MaterialField toField(const ScanLayer& l) {
    MaterialField f;
    f.size = l.size;
    const size_t n = size_t(l.size) * size_t(l.size);
    f.albedo.resize(n * 3);
    f.alpha.resize(n);
    f.normal.resize(n * 3);
    f.ao.resize(n);
    f.height.resize(n);
    float lut[256];
    for (int i = 0; i < 256; ++i) {
        const float c = float(i) / 255.0f;
        lut[i] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }
    // height range: 1st and 99th percentile (a few outlier pebbles must not flatten the rest)
    size_t hist[256] = {};
    for (uint8_t h : l.height) ++hist[h];
    int lo = 0, hi = 255;
    for (size_t acc = 0; lo < 255 && (acc += hist[lo]) <= n / 100;) ++lo;
    for (size_t acc = 0; hi > 0 && (acc += hist[hi]) <= n / 100;) --hi;
    const float hScale = hi > lo ? 1.0f / float(hi - lo) : 0.0f;
    const float sign = l.normalDirectX ? -1.0f : 1.0f;
    for (size_t i = 0; i < n; ++i) {
        for (int c = 0; c < 3; ++c) f.albedo[i * 3 + size_t(c)] = lut[l.albedo[i * 3 + size_t(c)]];
        f.alpha[i] = float(l.rough[i]) / 255.0f;
        float v[3];
        for (int c = 0; c < 3; ++c) v[c] = float(l.normal[i * 3 + size_t(c)]) / 127.5f - 1.0f;
        v[1] *= sign;
        v[2] = std::max(v[2], 0.0f);
        const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        for (int c = 0; c < 3; ++c) f.normal[i * 3 + size_t(c)] = len > 1e-6f ? v[c] / len : (c == 2 ? 1.0f : 0.0f);
        f.ao[i] = float(l.ao[i]) / 255.0f;
        f.height[i] = hi > lo ? std::clamp(float(int(l.height[i]) - lo) * hScale, 0.0f, 1.0f) : 0.5f;
    }
    return f;
}

std::array<float, 3> matchAlbedoMean(MaterialField& scan, const MaterialField& reference, float strength) {
    auto mean = [](const MaterialField& f) {
        std::array<double, 3> m{};
        const size_t n = f.albedo.size() / 3;
        for (size_t i = 0; i < n; ++i)
            for (int c = 0; c < 3; ++c) m[size_t(c)] += f.albedo[i * 3 + size_t(c)];
        for (double& v : m) v /= double(std::max<size_t>(n, 1));
        return m;
    };
    const std::array<double, 3> a = mean(scan), b = mean(reference);
    std::array<float, 3> gain{};
    for (int c = 0; c < 3; ++c) {
        const float g = a[size_t(c)] > 1e-6 ? float(b[size_t(c)] / a[size_t(c)]) : 1.0f;
        gain[size_t(c)] = 1.0f + (std::clamp(g, 0.1f, 10.0f) - 1.0f) * std::clamp(strength, 0.0f, 1.0f);
    }
    for (size_t i = 0; i < scan.albedo.size(); ++i) scan.albedo[i] = std::min(scan.albedo[i] * gain[i % 3], 1.0f);
    return gain;
}

void toModulation(MaterialField& f, float albedoContrast, float chroma, float roughContrast) {
    const size_t n = f.alpha.size();
    if (n == 0) return;
    double m[3] = {}, r = 0;
    for (size_t i = 0; i < n; ++i) {
        for (int c = 0; c < 3; ++c) m[c] += f.albedo[i * 3 + size_t(c)];
        r += f.alpha[i];
    }
    float mean[3];
    for (int c = 0; c < 3; ++c) mean[c] = std::max(float(m[c] / double(n)), 1e-4f);
    const float meanRough = float(r / double(n));
    auto lum = [](const float* v) { return 0.2126f * v[0] + 0.7152f * v[1] + 0.0722f * v[2]; };
    const float meanLum = std::max(lum(mean), 1e-4f);
    const float k = std::clamp(chroma, 0.0f, 1.0f);
    for (size_t i = 0; i < n; ++i) {
        float* a = &f.albedo[i * 3];
        const float l = lum(a) / meanLum;
        for (int c = 0; c < 3; ++c) {
            const float mul = 1.0f + ((l + (a[c] / mean[c] - l) * k) - 1.0f) * albedoContrast;
            a[c] = std::clamp(mul, 0.0f, 2.0f) * 0.5f;
        }
        f.alpha[i] = std::clamp(0.5f + (f.alpha[i] - meanRough) * roughContrast, 0.0f, 1.0f);
    }
    f.modulation = true;
}

}  // namespace mm::scan
