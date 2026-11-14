#pragma once
#include <array>
#include <cstdint>

namespace mm {

/** Seeded 2D simplex noise with fractal helpers. Output roughly in [-1, 1]. */
class SimplexNoise {
public:
    explicit SimplexNoise(uint32_t seed);

    double noise2(double x, double y) const;
    /** Fractal Brownian motion, normalized to roughly [-1, 1]. */
    double fbm(double x, double y, int octaves = 4, double lacunarity = 2.0, double gain = 0.5) const;
    /** Ridged multifractal in [0, 1]; values near 1 form long winding ridges (tunnels). */
    double ridged(double x, double y, int octaves = 3) const;

private:
    std::array<uint8_t, 512> perm_{};
};

}  // namespace mm
