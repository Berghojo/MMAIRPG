#include "game/content/materials.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {

float sat(float v) { return std::clamp(v, 0.0f, 1.0f); }
float sstep(float a, float b, float x) {
    const float t = sat((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}
float mixf(float a, float b, float t) { return a + (b - a) * t; }
MaterialSample mixS(const MaterialSample& a, const MaterialSample& b, float t) {
    return {mixf(a.r, b.r, t), mixf(a.g, b.g, t), mixf(a.b, b.b, t), mixf(a.alpha, b.alpha, t), mixf(a.height, b.height, t), mixf(a.ao, b.ao, t)};
}
MaterialSample col(float r, float g, float b, float alpha, float h, float ao = 1) { return {r, g, b, alpha, h, ao}; }

MaterialSample grass(float u, float v, const TexNoise& n) {
    const float base = n.fbm(u, v, 8, 5);
    // dense, isotropic speckle of tiny leaves (no directional streaks)
    float f1, f2;
    uint32_t id;
    n.voronoi(u, v, 96, f1, f2, id);
    const float blades = sstep(0.6f, 0.1f, f1) * (0.6f + 0.4f * float(id % 11) / 10.0f) * 0.45f + n.value(u * 256, v * 256, 256) * 0.55f;
    const float dry = sstep(0.45f, 0.75f, n.fbm(u + 0.37f, v + 0.11f, 4, 4));
    const float soil = sstep(0.62f, 0.38f, base * 0.7f + blades * 0.3f);
    MaterialSample green = col(mixf(0.03f, 0.07f, blades), mixf(0.06f, 0.12f, blades), mixf(0.014f, 0.03f, blades), 0.85f, 0.4f + blades * 0.5f);
    const MaterialSample hay = col(mixf(0.16f, 0.26f, blades), mixf(0.14f, 0.22f, blades), mixf(0.05f, 0.09f, blades), 0.86f, 0.45f + blades * 0.45f);
    green = mixS(green, hay, dry * 0.3f);
    const MaterialSample dirt = col(0.07f, 0.05f, 0.032f, 0.92f, 0.15f + base * 0.2f, 0.75f);
    MaterialSample s = mixS(green, dirt, soil * 0.45f);
    s.ao = mixf(0.65f, 1.0f, blades);
    return s;
}

MaterialSample forest(float u, float v, const TexNoise& n) {
    const float base = n.fbm(u, v, 6, 6);
    float f1, f2;
    uint32_t id;
    n.voronoi(u, v, 24, f1, f2, id);
    const float pebble = sstep(0.38f, 0.22f, f1) * (float(id % 7) < 2 ? 1.f : 0.f);
    const float leaves = sstep(0.55f, 0.75f, n.value(u * 64, v * 64, 64)) * sstep(0.4f, 0.6f, base);
    // dark humus covered with needle litter
    const float litter = n.value(u * 140, v * 140, 140) * 0.5f + n.value(u * 300, v * 60, 60) * 0.5f;
    MaterialSample soil = col(mixf(0.025f, 0.05f, base), mixf(0.018f, 0.034f, base), mixf(0.01f, 0.02f, base), 0.93f, base * 0.5f, mixf(0.6f, 1, base));
    const MaterialSample needlesL = col(0.075f, 0.045f, 0.02f, 0.85f, 0.5f + litter * 0.2f);
    soil = mixS(soil, needlesL, sstep(0.35f, 0.65f, litter) * 0.7f);
    const MaterialSample leaf = col(0.11f, 0.06f, 0.025f, 0.8f, 0.55f + base * 0.2f);
    const MaterialSample stone = col(0.13f, 0.125f, 0.11f, 0.7f, 0.6f + (0.38f - f1));
    soil = mixS(soil, leaf, leaves * 0.8f);
    return mixS(soil, stone, pebble);
}

MaterialSample rock(float u, float v, const TexNoise& n) {
    const float warp = n.fbm(u, v, 4, 4);
    const float strata = 0.5f + 0.5f * std::sin((v * 14.0f + warp * 3.0f) * 6.2831853f);
    const float detail = n.fbm(u, v, 16, 5);
    float f1, f2;
    uint32_t id;
    n.voronoi(u + warp * 0.08f, v, 6, f1, f2, id);
    const float crack = sstep(0.07f, 0.0f, f2 - f1);
    const float tone = 0.8f + 0.35f * float(id % 13) / 13.f;
    const float g = (0.2f + strata * 0.07f + detail * 0.12f) * tone;
    MaterialSample s = col(g * 1.02f, g * 0.98f, g * 0.92f, mixf(0.68f, 0.82f, detail), 0.35f + detail * 0.4f + strata * 0.15f - crack * 0.35f,
                           1.0f - crack * 0.6f);
    const float lichen = sstep(0.62f, 0.78f, n.fbm(u + 0.5f, v + 0.2f, 8, 4)) * (1 - crack);
    s = mixS(s, col(0.17f, 0.18f, 0.1f, 0.9f, s.height + 0.03f, s.ao), lichen * 0.55f);
    return s;
}

MaterialSample sand(float u, float v, const TexNoise& n) {
    const float warp = n.fbm(u, v, 3, 3);
    const float ripples = 0.5f + 0.5f * std::sin((u * 22.0f + v * 6.0f + warp * 4.0f) * 6.2831853f);
    const float grain = n.value(u * 256, v * 256, 256);
    const float g = 0.9f + grain * 0.15f;
    return col(0.42f * g, 0.35f * g, 0.24f * g, 0.93f, ripples * 0.6f + grain * 0.3f, mixf(0.85f, 1.0f, ripples));
}

MaterialSample snow(float u, float v, const TexNoise& n) {
    const float f = n.fbm(u, v, 4, 5);
    const float sparkle = n.value(u * 256, v * 256, 256);
    return col(0.78f + f * 0.08f, 0.8f + f * 0.08f, 0.86f + f * 0.06f, sparkle > 0.92f ? 0.15f : 0.55f, f, 1.0f);
}

MaterialSample bark(float u, float v, const TexNoise& n) {
    const float fib = n.value(u * 24, v * 3, 24) * 0.6f + n.value(u * 60, v * 8, 60) * 0.4f;
    const float cracks = sstep(0.42f, 0.3f, n.value(u * 10, v * 2, 10) * 0.7f + fib * 0.3f);
    const float g = mixf(0.1f, 0.19f, fib);
    return col(g, g * 0.82f, g * 0.66f, 0.9f, fib * 0.8f - cracks * 0.5f + 0.3f, 1 - cracks * 0.55f);
}

MaterialSample birch(float u, float v, const TexNoise& n) {
    const float base = n.fbm(u, v, 4, 4);
    const float marks = sstep(0.62f, 0.7f, n.value(u * 6, v * 30, 6)) * sstep(0.3f, 0.5f, base);
    const float g = 0.72f + base * 0.12f;
    MaterialSample s = col(g, g * 0.97f, g * 0.9f, 0.6f, 0.6f - marks * 0.3f, 1);
    return mixS(s, col(0.05f, 0.045f, 0.04f, 0.8f, 0.3f, 0.7f), marks);
}

/** Spruce twig card: a stem with dense needles, alpha-tested. */
MaterialSample needles(float u, float v, const TexNoise& n) {
    const float cx = 0.5f + (v - 0.5f) * 0.05f;
    const float taper = 0.48f * (1.0f - v * 0.75f);  // wide at the base (v=0), narrow tip
    const float dx = std::abs(u - cx);
    const float stem = sstep(0.018f, 0.008f, dx);
    float needle = 0;
    for (int side = -1; side <= 1; side += 2) {
        // needles: thin diagonal strokes from the stem outwards
        const float along = (v * 70.0f + (u - cx) * float(side) * 60.0f);
        const float line = std::abs(std::fmod(along, 1.0f) - 0.5f);
        needle = std::max(needle, sstep(0.18f, 0.06f, line) * (float(side) * (u - cx) > 0 ? 1.f : 0.f));
    }
    const float edge = taper * (0.75f + 0.25f * n.value(u * 8, v * 40, 8));
    const float inside = dx < edge ? 1.f : 0.f;
    // dense core of overlapping needles, frayed towards the edge
    const float core = sstep(edge, edge * 0.55f, dx) * (n.value(u * 90, v * 90, 90) > 0.25f ? 1.f : 0.f);
    const float a = std::max(stem, std::max(needle * inside, core));
    const float shade = 0.75f + 0.25f * n.value(u * 30, v * 30, 30);
    return col(0.035f * shade, 0.075f * shade, 0.035f * shade, a, 0.5f + needle * 0.3f, mixf(0.6f, 1.0f, dx / 0.5f));
}

/** Leaf cluster card: overlapping elliptic leaves. */
MaterialSample leaves(float u, float v, const TexNoise& n) {
    float best = 0, shade = 0;
    for (int i = 0; i < 26; ++i) {
        const uint32_t h = hash2(n.seed ^ 777u, i, 3);
        const float cx = 0.12f + 0.76f * float(h & 255) / 255.f, cy = 0.12f + 0.76f * float((h >> 8) & 255) / 255.f;
        const float ang = float((h >> 16) & 255) / 255.f * 6.2831853f;
        const float dx = u - cx, dy = v - cy;
        const float lx = dx * std::cos(ang) + dy * std::sin(ang), ly = -dx * std::sin(ang) + dy * std::cos(ang);
        const float e = (lx * lx) / (0.085f * 0.085f) + (ly * ly) / (0.045f * 0.045f);
        if (e < 1.0f && 1.0f - e > best * 0.3f) {
            best = std::max(best, 1.0f - e);
            shade = float((h >> 24) & 255) / 255.f;
        }
    }
    const float a = best > 0.02f ? 1.f : 0.f;
    const float g = 0.7f + shade * 0.4f;
    return col(0.06f * g, 0.13f * g, 0.035f * g, a, 0.4f + best * 0.5f, 0.7f + best * 0.3f);
}

}  // namespace

namespace {
MaterialSpec spec(const char* name, MaterialRecipe r, uint32_t seed, float normalStrength, float ao, bool cutout = false) {
    MaterialSpec s;
    s.name = name;
    s.recipe = std::move(r);
    s.seed = seed;
    s.normalStrength = normalStrength;
    s.aoStrength = ao;
    s.cutout = cutout;
    return s;
}
std::vector<MaterialPixels> build(JobSystem& jobs, int size, const std::vector<MaterialSpec>& specs) {
    std::vector<MaterialPixels> out;
    for (const MaterialSpec& s : specs) out.push_back(toPixels(synthesizeField(jobs, size, s)));
    return out;
}
}  // namespace

std::vector<MaterialSpec> terrainMaterialSpecs(uint32_t seed) {
    std::vector<MaterialSpec> s(TERRAIN_LAYERS);
    s[T_GRASS] = spec("grass", grass, seed + 1, 2.2f, 0.6f);
    s[T_FOREST] = spec("forest", forest, seed + 2, 8.0f, 0.8f);
    s[T_ROCK] = spec("rock", rock, seed + 3, 10.0f, 0.9f);
    s[T_SAND] = spec("sand", sand, seed + 4, 4.0f, 0.4f);
    s[T_SNOW] = spec("snow", snow, seed + 5, 3.0f, 0.3f);
    return s;
}

std::vector<MaterialSpec> vegetationMaterialSpecs(uint32_t seed) {
    std::vector<MaterialSpec> s(VEGETATION_LAYERS);
    s[V_BARK] = spec("bark", bark, seed + 11, 8.0f, 0.8f);
    s[V_NEEDLES] = spec("needles", needles, seed + 12, 3.0f, 0.0f, true);
    s[V_LEAVES] = spec("leaves", leaves, seed + 13, 3.0f, 0.0f, true);
    s[V_BIRCH] = spec("birch", birch, seed + 14, 5.0f, 0.5f);
    return s;
}

std::vector<MaterialPixels> buildTerrainMaterials(JobSystem& jobs, int size, uint32_t seed) {
    return build(jobs, size, terrainMaterialSpecs(seed));
}
std::vector<MaterialPixels> buildVegetationMaterials(JobSystem& jobs, int size, uint32_t seed) {
    return build(jobs, size, vegetationMaterialSpecs(seed));
}

}  // namespace game
