#include "engine/render/texgen.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/vecmath.hpp"

namespace mm {
namespace {
uint8_t toSrgb8(float linear) {
    linear = std::clamp(linear, 0.0f, 1.0f);
    const float s = linear <= 0.0031308f ? linear * 12.92f : 1.055f * std::pow(linear, 1 / 2.4f) - 0.055f;
    return uint8_t(std::lround(s * 255));
}
uint8_t toUnorm8(float v) { return uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); }

inline size_t wrapIndex(int x, int y, int size) {
    return size_t((y % size + size) % size) * size_t(size) + size_t((x % size + size) % size);
}

/** Opacity coverage of an alpha-tested layer at the 0.5 threshold. */
float coverage(const std::vector<float>& alpha, float scale) {
    size_t n = 0;
    for (float a : alpha) n += a * scale >= 0.5f;
    return float(n) / float(alpha.size());
}

/** Roughness for a mip whose mean normal has length `len` (Toksvig-style variance -> GGX alpha). */
float varianceRoughness(float rough, float len) {
    const float a = rough * rough;
    const float a2 = std::min(1.0f, a * a + 2.0f * std::max(0.0f, 1.0f - len));
    return std::min(1.0f, std::sqrt(std::sqrt(a2)));
}
}  // namespace

MaterialField synthesizeField(JobSystem& jobs, int size, const MaterialSpec& spec) {
    if (spec.supersample) {
        MaterialSpec once = spec;
        once.supersample = false;
        return downsampleField(jobs, synthesizeField(jobs, size * 2, once));
    }
    MaterialField f;
    f.size = size;
    f.cutout = spec.cutout;
    f.modulation = spec.modulation;
    const size_t n = size_t(size) * size_t(size);
    f.albedo.resize(n * 3);
    f.alpha.resize(n);
    f.normal.resize(n * 3);
    f.ao.resize(n);
    f.height.resize(n);
    const TexNoise noise{spec.seed};
    jobs.parallelFor(size, 8, [&](int y0, int y1) {
        for (int y = y0; y < y1; ++y)
            for (int x = 0; x < size; ++x) {
                const MaterialSample s = spec.recipe((float(x) + 0.5f) / float(size), (float(y) + 0.5f) / float(size), noise);
                const size_t i = size_t(y) * size_t(size) + size_t(x);
                f.albedo[i * 3 + 0] = s.r;
                f.albedo[i * 3 + 1] = s.g;
                f.albedo[i * 3 + 2] = s.b;
                f.alpha[i] = std::clamp(s.alpha, 0.0f, 1.0f);
                f.ao[i] = std::clamp(s.ao, 0.0f, 1.0f);
                f.height[i] = s.height;
            }
    });
    // height in texel units (consistent with the central-difference normals below)
    const float strength = spec.normalStrength * float(size) / 512.0f;
    auto H = [&](int x, int y) { return f.height[wrapIndex(x, y, size)] * strength * 2.0f; };
    jobs.parallelFor(size, 16, [&](int y0, int y1) {
        for (int y = y0; y < y1; ++y)
            for (int x = 0; x < size; ++x) {
                const float dx = (H(x + 1, y) - H(x - 1, y)) * 0.5f, dy = (H(x, y + 1) - H(x, y - 1)) * 0.5f;
                const Vec3 nrm = normalize(Vec3{-dx, -dy, 1.0f});
                const size_t i = size_t(y) * size_t(size) + size_t(x);
                f.normal[i * 3 + 0] = nrm.x;
                f.normal[i * 3 + 1] = nrm.y;
                f.normal[i * 3 + 2] = nrm.z;
            }
    });
    if (spec.aoStrength > 0) {
        // horizon-based AO: highest elevation angle in 8 directions within a fixed texture-space radius
        const float scale = float(size) / 512.0f;
        const float radii[] = {1, 2, 3, 5, 8, 12, 18};
        std::vector<float> horizon(n);
        jobs.parallelFor(size, 8, [&](int y0, int y1) {
            for (int y = y0; y < y1; ++y)
                for (int x = 0; x < size; ++x) {
                    const float h0 = H(x, y);
                    float occl = 0;
                    for (int d = 0; d < 8; ++d) {
                        const float ang = float(d) * 0.7853982f;
                        const float cx = std::cos(ang), cy = std::sin(ang);
                        float maxTan = 0;
                        for (float r : radii) {
                            const float rr = std::max(1.0f, r * scale);
                            const float t = (H(x + int(std::lround(cx * rr)), y + int(std::lround(cy * rr))) - h0) / rr;
                            maxTan = std::max(maxTan, t);
                        }
                        occl += maxTan / std::sqrt(1.0f + maxTan * maxTan);
                    }
                    horizon[size_t(y) * size_t(size) + size_t(x)] = 1.0f - spec.aoStrength * occl / 8.0f;
                }
        });
        for (size_t i = 0; i < n; ++i) f.ao[i] = std::clamp(f.ao[i] * horizon[i], 0.0f, 1.0f);
    }
    return f;
}

MaterialField downsampleField(JobSystem& jobs, const MaterialField& f) {
    MaterialField o;
    o.size = std::max(1, f.size / 2);
    o.cutout = f.cutout;
    o.modulation = f.modulation;
    const size_t n = size_t(o.size) * size_t(o.size);
    o.albedo.resize(n * 3);
    o.alpha.resize(n);
    o.normal.resize(n * 3);
    o.ao.resize(n);
    o.height.resize(n);
    jobs.parallelFor(o.size, 16, [&](int y0, int y1) {
        for (int y = y0; y < y1; ++y)
            for (int x = 0; x < o.size; ++x) {
                const size_t d = size_t(y) * size_t(o.size) + size_t(x);
                size_t s[4];
                for (int k = 0; k < 4; ++k)
                    s[k] = size_t(std::min(y * 2 + (k >> 1), f.size - 1)) * size_t(f.size) + size_t(std::min(x * 2 + (k & 1), f.size - 1));
                for (int c = 0; c < 3; ++c) {
                    o.albedo[d * 3 + size_t(c)] = (f.albedo[s[0] * 3 + size_t(c)] + f.albedo[s[1] * 3 + size_t(c)] + f.albedo[s[2] * 3 + size_t(c)] +
                                                   f.albedo[s[3] * 3 + size_t(c)]) * 0.25f;
                    o.normal[d * 3 + size_t(c)] = (f.normal[s[0] * 3 + size_t(c)] + f.normal[s[1] * 3 + size_t(c)] + f.normal[s[2] * 3 + size_t(c)] +
                                                   f.normal[s[3] * 3 + size_t(c)]) * 0.25f;
                }
                o.alpha[d] = (f.alpha[s[0]] + f.alpha[s[1]] + f.alpha[s[2]] + f.alpha[s[3]]) * 0.25f;
                o.ao[d] = (f.ao[s[0]] + f.ao[s[1]] + f.ao[s[2]] + f.ao[s[3]]) * 0.25f;
                o.height[d] = (f.height[s[0]] + f.height[s[1]] + f.height[s[2]] + f.height[s[3]]) * 0.25f;
            }
    });
    return o;
}

namespace {
struct LevelPixels {
    std::vector<uint8_t> albedo, normal, aux;  // RGBA8 (sRGB rgb), RG8, RG8
};
LevelPixels exportLevel(const MaterialField& f, float alphaScale) {
    const size_t n = size_t(f.size) * size_t(f.size);
    LevelPixels p;
    p.albedo.resize(n * 4);
    p.normal.resize(n * 2);
    p.aux.resize(n * 2);
    for (size_t i = 0; i < n; ++i) {
        const Vec3 nm{f.normal[i * 3], f.normal[i * 3 + 1], f.normal[i * 3 + 2]};
        const float len = length(nm);
        const Vec3 u = len > 1e-6f ? nm / len : Vec3{0, 0, 1};
        for (int c = 0; c < 3; ++c) p.albedo[i * 4 + size_t(c)] = toSrgb8(f.albedo[i * 3 + size_t(c)]);
        p.albedo[i * 4 + 3] = toUnorm8(f.cutout       ? f.alpha[i] * alphaScale
                                          : f.modulation ? f.alpha[i]  // offset: base roughness unknown here, the shader adds variance
                                                         : varianceRoughness(f.alpha[i], len));
        p.normal[i * 2] = toUnorm8(u.x * 0.5f + 0.5f);
        p.normal[i * 2 + 1] = toUnorm8(u.y * 0.5f + 0.5f);
        p.aux[i * 2] = toUnorm8(f.ao[i]);
        p.aux[i * 2 + 1] = toUnorm8(f.height[i]);
    }
    return p;
}
}  // namespace

MaterialPixels toPixels(const MaterialField& f) {
    const LevelPixels p = exportLevel(f, 1.0f);
    MaterialPixels out;
    out.size = f.size;
    out.albedo = p.albedo;
    const size_t n = size_t(f.size) * size_t(f.size);
    out.normal.resize(n * 4);
    for (size_t i = 0; i < n; ++i) {
        out.normal[i * 4 + 0] = p.normal[i * 2];
        out.normal[i * 4 + 1] = p.normal[i * 2 + 1];
        out.normal[i * 4 + 2] = p.aux[i * 2];
        out.normal[i * 4 + 3] = p.aux[i * 2 + 1];
    }
    return out;
}

BakedMaterialArrays bakeMaterialArrays(JobSystem& jobs, const std::vector<MaterialField>& layers) {
    BakedMaterialArrays b;
    if (layers.empty()) return b;
    const int size = layers[0].size;
    int mips = 1;
    for (int s = size; s > 1; s >>= 1) ++mips;
    tex::DdsTexture* arrays[3] = {&b.albedo, &b.normal, &b.aux};
    const uint32_t formats[3] = {tex::DXGI_BC7_UNORM_SRGB, tex::DXGI_BC5_UNORM, tex::DXGI_BC5_UNORM};
    for (int a = 0; a < 3; ++a) {
        tex::DdsTexture& t = *arrays[a];
        t.format = formats[a];
        t.width = t.height = size;
        t.layers = int(layers.size());
        t.mips = mips;
        t.data.resize(t.layerSize() * size_t(t.layers));
    }
    for (size_t l = 0; l < layers.size(); ++l) {
        MaterialField level = layers[l];
        const float targetCoverage = level.cutout ? coverage(level.alpha, 1.0f) : 0.0f;
        for (int m = 0; m < mips; ++m) {
            if (m > 0) level = downsampleField(jobs, level);
            float alphaScale = 1.0f;
            if (level.cutout && m > 0 && targetCoverage > 0) {
                // binary search the alpha scale that restores the top level's alpha-test coverage
                float lo = 0.25f, hi = 8.0f;
                for (int it = 0; it < 18; ++it) {
                    const float mid = (lo + hi) * 0.5f;
                    (coverage(level.alpha, mid) < targetCoverage ? lo : hi) = mid;
                }
                alphaScale = (lo + hi) * 0.5f;
            }
            const LevelPixels px = exportLevel(level, alphaScale);
            const std::vector<uint8_t> blocks[3] = {tex::compressBC7(px.albedo.data(), level.size, level.size, &jobs),
                                                    tex::compressBC5(px.normal.data(), level.size, level.size, &jobs),
                                                    tex::compressBC5(px.aux.data(), level.size, level.size, &jobs)};
            for (int a = 0; a < 3; ++a)
                std::copy(blocks[a].begin(), blocks[a].end(), arrays[a]->data.begin() + std::ptrdiff_t(arrays[a]->offset(int(l), m)));
        }
    }
    return b;
}

MaterialPixels synthesizeMaterial(JobSystem& jobs, int size, uint32_t seed, const MaterialRecipe& recipe, float normalStrength) {
    MaterialSpec spec;
    spec.recipe = recipe;
    spec.seed = seed;
    spec.normalStrength = normalStrength * 512.0f / float(size);  // legacy: strength is per texel at any size
    return toPixels(synthesizeField(jobs, size, spec));
}

}  // namespace mm
