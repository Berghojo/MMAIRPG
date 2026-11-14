#include "engine/core/noise.hpp"

#include <cmath>

#include "engine/core/rng.hpp"

namespace mm {
namespace {
const double F2 = 0.5 * (std::sqrt(3.0) - 1.0);
const double G2 = (3.0 - std::sqrt(3.0)) / 6.0;
constexpr double GX[8] = {1, -1, 1, -1, 1, -1, 0, 0};
constexpr double GY[8] = {1, 1, -1, -1, 0, 0, 1, -1};
}  // namespace

SimplexNoise::SimplexNoise(uint32_t seed) {
    Rng rng(seed);
    std::array<uint8_t, 256> p{};
    for (int i = 0; i < 256; ++i) p[i] = uint8_t(i);
    for (int i = 255; i > 0; --i) {
        const int j = int(rng.next() * (i + 1));
        std::swap(p[i], p[j]);
    }
    for (int i = 0; i < 512; ++i) perm_[i] = p[i & 255];
}

double SimplexNoise::noise2(double xin, double yin) const {
    const double s = (xin + yin) * F2;
    const int i = int(std::floor(xin + s));
    const int j = int(std::floor(yin + s));
    const double t = (i + j) * G2;
    const double x0 = xin - (i - t), y0 = yin - (j - t);
    const int i1 = x0 > y0 ? 1 : 0, j1 = x0 > y0 ? 0 : 1;
    const double x1 = x0 - i1 + G2, y1 = y0 - j1 + G2;
    const double x2 = x0 - 1 + 2 * G2, y2 = y0 - 1 + 2 * G2;
    const int ii = i & 255, jj = j & 255;

    double n = 0;
    auto corner = [&](double x, double y, int g) {
        double tt = 0.5 - x * x - y * y;
        if (tt > 0) {
            tt *= tt;
            n += tt * tt * (GX[g] * x + GY[g] * y);
        }
    };
    corner(x0, y0, perm_[ii + perm_[jj]] & 7);
    corner(x1, y1, perm_[ii + i1 + perm_[jj + j1]] & 7);
    corner(x2, y2, perm_[ii + 1 + perm_[jj + 1]] & 7);
    const double v = 70.0 * n;
    return v < -1 ? -1 : (v > 1 ? 1 : v);
}

double SimplexNoise::fbm(double x, double y, int octaves, double lacunarity, double gain) const {
    double amp = 1, freq = 1, sum = 0, norm = 0;
    for (int o = 0; o < octaves; ++o) {
        sum += amp * noise2(x * freq + o * 17.31, y * freq - o * 11.73);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return sum / norm;
}

double SimplexNoise::ridged(double x, double y, int octaves) const {
    double amp = 1, freq = 1, sum = 0, norm = 0;
    for (int o = 0; o < octaves; ++o) {
        const double n = 1.0 - std::abs(noise2(x * freq + o * 31.7, y * freq + o * 7.1));
        sum += amp * n * n;
        norm += amp;
        amp *= 0.5;
        freq *= 2;
    }
    return sum / norm;
}

}  // namespace mm
