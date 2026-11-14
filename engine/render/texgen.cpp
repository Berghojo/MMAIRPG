#include "engine/render/texgen.hpp"

#include <algorithm>

#include "engine/core/vecmath.hpp"

namespace mm {
namespace {
uint8_t toSrgb8(float linear) {
    linear = std::clamp(linear, 0.0f, 1.0f);
    const float s = linear <= 0.0031308f ? linear * 12.92f : 1.055f * std::pow(linear, 1 / 2.4f) - 0.055f;
    return uint8_t(std::lround(s * 255));
}
uint8_t toUnorm8(float v) { return uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); }
}  // namespace

MaterialPixels synthesizeMaterial(JobSystem& jobs, int size, uint32_t seed, const MaterialRecipe& recipe, float normalStrength) {
    MaterialPixels out;
    out.size = size;
    out.albedo.resize(size_t(size) * size_t(size) * 4);
    out.normal.resize(size_t(size) * size_t(size) * 4);
    std::vector<float> height(size_t(size) * size_t(size));
    TexNoise noise{seed};
    jobs.parallelFor(size, 16, [&](int y0, int y1) {
        for (int y = y0; y < y1; ++y)
            for (int x = 0; x < size; ++x) {
                const MaterialSample s = recipe((float(x) + 0.5f) / float(size), (float(y) + 0.5f) / float(size), noise);
                const size_t i = size_t(y) * size_t(size) + size_t(x);
                out.albedo[i * 4 + 0] = toSrgb8(s.r);
                out.albedo[i * 4 + 1] = toSrgb8(s.g);
                out.albedo[i * 4 + 2] = toSrgb8(s.b);
                out.albedo[i * 4 + 3] = toUnorm8(s.alpha);
                out.normal[i * 4 + 2] = toUnorm8(s.ao);
                out.normal[i * 4 + 3] = toUnorm8(s.height);
                height[i] = s.height;
            }
    });
    // tangent-space normals from the (wrapping) height field
    jobs.parallelFor(size, 32, [&](int y0, int y1) {
        auto h = [&](int x, int y) { return height[size_t(((y % size) + size) % size) * size_t(size) + size_t(((x % size) + size) % size)]; };
        for (int y = y0; y < y1; ++y)
            for (int x = 0; x < size; ++x) {
                const float dx = (h(x + 1, y) - h(x - 1, y)) * normalStrength;
                const float dy = (h(x, y + 1) - h(x, y - 1)) * normalStrength;
                const Vec3 n = normalize(Vec3{-dx, -dy, 1.0f});
                const size_t i = size_t(y) * size_t(size) + size_t(x);
                out.normal[i * 4 + 0] = toUnorm8(n.x * 0.5f + 0.5f);
                out.normal[i * 4 + 1] = toUnorm8(n.y * 0.5f + 0.5f);
            }
    });
    return out;
}

}  // namespace mm
