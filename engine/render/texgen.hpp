#pragma once
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/core/rng.hpp"
#include "engine/render/texcodec.hpp"

namespace mm {

/** Tileable (periodic) procedural noise for texture synthesis. Coordinates in [0, period). */
struct TexNoise {
    uint32_t seed = 1;

    float lattice(int x, int y, int period) const {
        x = ((x % period) + period) % period;
        y = ((y % period) + period) % period;
        return float(hash2(seed, x, y) >> 8) * (1.0f / 16777216.0f);
    }
    /** Periodic value noise in [0,1]. */
    float value(float x, float y, int period) const {
        const float fx0 = std::floor(x), fy0 = std::floor(y);
        const int ix = int(fx0), iy = int(fy0);
        float fx = x - fx0, fy = y - fy0;
        fx = fx * fx * (3 - 2 * fx);
        fy = fy * fy * (3 - 2 * fy);
        const float a = lattice(ix, iy, period), b = lattice(ix + 1, iy, period), c = lattice(ix, iy + 1, period),
                    d = lattice(ix + 1, iy + 1, period);
        return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
    }
    /** Periodic fBm in [0,1]; u,v in [0,1). */
    float fbm(float u, float v, int baseFreq, int octaves, float gain = 0.5f) const {
        float sum = 0, amp = 1, norm = 0;
        int f = baseFreq;
        for (int o = 0; o < octaves; ++o) {
            sum += amp * value(u * float(f), v * float(f), f);
            norm += amp;
            amp *= gain;
            f *= 2;
        }
        return sum / norm;
    }
    /** Periodic gradient (Perlin) noise in about [-1,1]: smoother and less grid-aligned than value noise. */
    float gradient(float x, float y, int period, int periodY = 0) const {
        const int py = periodY > 0 ? periodY : period;
        const float fx0 = std::floor(x), fy0 = std::floor(y);
        const int ix = int(fx0), iy = int(fy0);
        const float fx = x - fx0, fy = y - fy0;
        auto g = [&](int cx, int cy, float dx, float dy) {
            cx = ((cx % period) + period) % period;
            cy = ((cy % py) + py) % py;
            const float a = float(hash2(seed ^ 0x9e37u, cx, cy) >> 8) * (6.2831853f / 16777216.0f);
            return std::cos(a) * dx + std::sin(a) * dy;
        };
        auto fade = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); };
        const float u = fade(fx), v = fade(fy);
        const float a = g(ix, iy, fx, fy), b = g(ix + 1, iy, fx - 1, fy), c = g(ix, iy + 1, fx, fy - 1), d = g(ix + 1, iy + 1, fx - 1, fy - 1);
        return 1.41f * (a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v);
    }
    /** Periodic gradient fBm in about [-1,1]. */
    float gfbm(float u, float v, int baseFreq, int octaves, float gain = 0.5f) const {
        float sum = 0, amp = 1, norm = 0;
        int f = baseFreq;
        for (int o = 0; o < octaves; ++o) {
            sum += amp * gradient(u * float(f), v * float(f), f);
            norm += amp;
            amp *= gain;
            f *= 2;
        }
        return sum / norm;
    }
    /** Anisotropic periodic gradient fBm: `freqX` x `freqY` base cells over the unit square. */
    float gfbm2(float u, float v, int freqX, int freqY, int octaves, float gain = 0.5f) const {
        float sum = 0, amp = 1, norm = 0;
        int fx = freqX, fy = freqY;
        for (int o = 0; o < octaves; ++o) {
            sum += amp * gradient(u * float(fx), v * float(fy), fx, fy);
            norm += amp;
            amp *= gain;
            fx *= 2;
            fy *= 2;
        }
        return sum / norm;
    }
    /** Periodic Worley noise: distances to the nearest (f1) and second nearest (f2) feature point, plus cell id. */
    void voronoi(float u, float v, int cells, float& f1, float& f2, uint32_t& id) const {
        const float x = u * float(cells), y = v * float(cells);
        const int ix = int(std::floor(x)), iy = int(std::floor(y));
        f1 = f2 = 1e9f;
        id = 0;
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i) {
                const int cx = ix + i, cy = iy + j;
                const int wx = ((cx % cells) + cells) % cells, wy = ((cy % cells) + cells) % cells;
                const uint32_t h = hash2(seed ^ 0xabcdu, wx, wy);
                const float px = float(cx) + float(h & 1023) / 1023.f, py = float(cy) + float((h >> 10) & 1023) / 1023.f;
                const float d = std::sqrt((px - x) * (px - x) + (py - y) * (py - y));
                if (d < f1) {
                    f2 = f1;
                    f1 = d;
                    id = h;
                } else if (d < f2) {
                    f2 = d;
                }
            }
    }
};

/** One PBR material layer as produced by a recipe. */
struct MaterialPixels {
    int size = 0;
    std::vector<uint8_t> albedo;  // RGBA8 sRGB: rgb + (roughness for opaque layers | opacity for cutouts)
    std::vector<uint8_t> normal;  // RGBA8 linear: normal.xy, ambient occlusion, height
};

/** Per-pixel output of a material recipe. */
struct MaterialSample {
    float r = 0.5f, g = 0.5f, b = 0.5f;  // linear albedo
    float alpha = 1;                     // roughness (opaque) or opacity (cutout)
    float height = 0.5f;
    float ao = 1;
};

using MaterialRecipe = std::function<MaterialSample(float u, float v, const TexNoise& n)>;

/** How a material is synthesised and baked. */
struct MaterialSpec {
    const char* name = "";
    MaterialRecipe recipe;
    uint32_t seed = 1;
    /** Slope scale of the height channel, defined at 512 px; scaled with the resolution so a material
     *  looks the same at any bake size. */
    float normalStrength = 4;
    /** Horizon-based ambient occlusion computed from the height field (0 = recipe AO only). */
    float aoStrength = 0;
    /** Alpha is opacity (alpha-tested foliage) instead of roughness. */
    bool cutout = false;
    /** Evaluate at 2x resolution and filter down: anti-aliases millimetre detail (blades, needles). */
    bool supersample = false;
    /** Alpha is a roughness offset around 0.5 (modulation layers on top of another material): the bake keeps
     *  its mean instead of applying Toksvig, which only makes sense for absolute roughness. */
    bool modulation = false;
};

/** Full-precision material planes at one resolution. */
struct MaterialField {
    int size = 0;
    bool cutout = false;
    bool modulation = false;    // alpha is a roughness offset (see MaterialSpec)
    std::vector<float> albedo;  // linear rgb
    std::vector<float> alpha;   // roughness or opacity
    std::vector<float> normal;  // xyz: mean of unit normals; length < 1 encodes normal variance (mips)
    std::vector<float> ao, height;
};

/** Evaluates the recipe for every texel in parallel, derives normals and optional horizon AO from height. */
MaterialField synthesizeField(JobSystem& jobs, int size, const MaterialSpec& spec);
/** 2x2 box filter of a power-of-two field (linear albedo, normals averaged without renormalising). */
MaterialField downsampleField(JobSystem& jobs, const MaterialField& f);
/** RGBA8 export of the top level (runtime fallback format). */
MaterialPixels toPixels(const MaterialField& f);

/** Block-compressed arrays: albedo BC7 sRGB (rgb + roughness|opacity), normal BC5 (xy), aux BC5 (ao, height). */
struct BakedMaterialArrays {
    tex::DdsTexture albedo, normal, aux;
};
/**
 * Builds the full mip chain of every layer and compresses it. Lower mips get roughness increased by the
 * normal variance they average away (Toksvig), which keeps distant specular stable instead of shimmering,
 * and cutout layers keep their alpha-test coverage so foliage doesn't thin out with distance.
 */
BakedMaterialArrays bakeMaterialArrays(JobSystem& jobs, const std::vector<MaterialField>& layers);

/**
 * Evaluates a recipe for every texel in parallel (job system), then derives a tangent-space
 * normal map from the height channel.
 */
MaterialPixels synthesizeMaterial(JobSystem& jobs, int size, uint32_t seed, const MaterialRecipe& recipe, float normalStrength);

}  // namespace mm
