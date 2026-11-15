#include "game/content/materials.hpp"

#include <algorithm>
#include <cmath>

// Photoreal procedural materials.
//
// Real ground is not noise: it is discrete objects (blades, needles, leaves, pebbles, twigs, rock
// plates) lying on top of each other. Every recipe therefore builds a Surf by stacking scattered
// elements and keeping whichever is highest at a texel (soft-edged), on top of warped gradient-noise
// bases. Albedos are calibrated to measured linear values (fresh snow ~0.85, dry sand ~0.4,
// rock 0.15-0.3, grass/forest litter 0.03-0.2) so the PBR lighting and auto exposure behave like a
// photograph. Heights are normalised to [0,1]; normals and horizon AO are derived from them by the
// baker.
//
// Tile sizes in the world (keep element sizes physical): terrain grass/forest/sand 3.7 m and 11.3 m,
// rock triplanar 6 m (cliffs) / 3 m (boulders), snow 11.3 m, spruce bark ~0.75 x 2.5 m, birch bark
// ~1.1 x 2.4 m, foliage cards ~0.5-1.5 m.

namespace game {
using namespace mm;

namespace {

constexpr float TAU = 6.2831853f;

float sat(float v) { return std::clamp(v, 0.0f, 1.0f); }
float sstep(float a, float b, float x) {
    const float t = sat((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}
float mixf(float a, float b, float t) { return a + (b - a) * t; }

struct Col {
    float r = 0, g = 0, b = 0;
};
Col operator*(Col c, float s) { return {c.r * s, c.g * s, c.b * s}; }
Col mixc(Col a, Col b, float t) { return {mixf(a.r, b.r, t), mixf(a.g, b.g, t), mixf(a.b, b.b, t)}; }

/** Uniform [0,1) from an element hash and a salt. */
float rnd(uint32_t h, int salt) { return float(hash2(h, salt, 0x5bd1) >> 8) * (1.0f / 16777216.0f); }

/** The material being built at one texel: the top surface of everything stacked so far. */
struct Surf {
    float h = 0;  // height of the top surface, [0,1]
    Col a{0.1f, 0.1f, 0.1f};
    float rough = 0.85f;
    float ao = 1;     // cavity term on top of the baker's horizon AO
    float alpha = 1;  // opacity (cutout materials)
};

/** Puts a surface patch at height `h` over `s` where it is higher; `soft` is the blend width in height units. */
void place(Surf& s, float h, Col a, float rough, float soft = 0.012f) {
    const float t = sstep(-soft, soft, h - s.h);
    if (t <= 0) return;
    s.a = mixc(s.a, a, t);
    s.rough = mixf(s.rough, rough, t);
    s.h = std::max(s.h, mixf(s.h, h, t));
}

MaterialSample out(const Surf& s) { return {s.a.r, s.a.g, s.a.b, s.alpha < 1 ? s.alpha : s.rough, sat(s.h), sat(s.ao)}; }
MaterialSample outCutout(const Surf& s) { return {s.a.r, s.a.g, s.a.b, s.alpha, sat(s.h), sat(s.ao)}; }

/**
 * Tileable scatter: calls f(dx, dy, hash) for `perCell` elements in every cell within `reach` cells of
 * the texel. dx, dy is the texel position relative to the element centre in cell units (cells may be
 * anisotropic: cellsX x cellsY over the unit square).
 */
template <class F>
void scatter(float u, float v, int cellsX, int cellsY, int perCell, int reach, uint32_t salt, const TexNoise& n, F&& f) {
    const float x = u * float(cellsX), y = v * float(cellsY);
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    for (int j = -reach; j <= reach; ++j)
        for (int i = -reach; i <= reach; ++i) {
            const int cx = ix + i, cy = iy + j;
            const int wx = ((cx % cellsX) + cellsX) % cellsX, wy = ((cy % cellsY) + cellsY) % cellsY;
            for (int k = 0; k < perCell; ++k) {
                const uint32_t h = hash2(n.seed ^ salt ^ (uint32_t(k) * 0x9E3779B1u), wx, wy);
                f(x - (float(cx) + rnd(h, 1)), y - (float(cy) + rnd(h, 2)), h);
            }
        }
}

void rotate(float dx, float dy, float ang, float& lx, float& ly) {
    const float c = std::cos(ang), s = std::sin(ang);
    lx = dx * c + dy * s;
    ly = -dx * s + dy * c;
}

/** Tapered capsule along local x in [-len, len]; returns the cross-section height (0 outside, 1 on the axis). */
float capsule(float lx, float ly, float len, float r0, float r1, float* along = nullptr) {
    const float t = std::clamp(lx / len, -1.0f, 1.0f);
    const float r = mixf(r0, r1, t * 0.5f + 0.5f);
    const float ex = lx - t * len;
    const float d2 = (ex * ex + ly * ly) / (r * r);
    if (along) *along = t;
    return d2 < 1 ? std::sqrt(1 - d2) : 0.0f;
}

/** Irregular rounded stone of radius ~r; returns dome height in [0,1] (0 outside). */
float pebble(float dx, float dy, float r, uint32_t h) {
    const float ang = std::atan2(dy, dx);
    const float rr = r * (1 + 0.13f * std::cos(2 * ang + rnd(h, 11) * TAU) + 0.07f * std::cos(3 * ang + rnd(h, 12) * TAU) +
                          0.04f * std::cos(5 * ang + rnd(h, 13) * TAU));
    const float d = std::sqrt(dx * dx + dy * dy) / rr;
    return d < 1 ? std::pow(1 - d * d, 0.6f) : 0.0f;
}

/**
 * Ovate leaf along local x (base at -len, pointed tip at +len). Returns 0 outside, else the leaf's
 * surface height in [0,1] including upward-curled edges and a midrib groove. `across` in [-1,1].
 */
float leafShape(float lx, float ly, float len, float width, float serration, float* across = nullptr, float* along = nullptr) {
    const float x = lx / len;
    if (x <= -1 || x >= 1) return 0;
    const float base = std::pow(std::sin((x + 1) * 1.5707963f), 0.75f);  // rounded base, pointed tip
    float w = width * base * (1.18f - 0.38f * x);
    w *= 1 - serration * std::abs(std::sin(x * 26.0f));
    if (std::abs(ly) >= w) return 0;
    const float a = ly / w;
    if (across) *across = a;
    if (along) *along = x;
    const float curl = 0.35f * a * a;
    const float midrib = 0.12f * std::exp(-a * a * 90.0f);
    const float veins = 0.04f * std::max(0.0f, std::sin((x * 7.0f - std::abs(a) * 2.2f) * TAU * 0.5f));
    return 0.55f + curl - midrib - veins;
}

// ===================================================================================== terrain

MaterialSample grass(float u, float v, const TexNoise& n) {
    Surf s;
    // soil and humus between the plants
    const float soil = n.gfbm(u, v, 8, 5);
    s.a = mixc(Col{0.035f, 0.028f, 0.018f}, Col{0.06f, 0.045f, 0.03f}, sat(soil * 0.6f + 0.5f));
    s.h = 0.04f + 0.04f * soil;
    s.rough = 0.92f;
    // patchiness: thinner turf in some places
    auto density = [&](float px, float py) { return 0.85f + 0.3f * n.gradient(px * 6.0f, py * 6.0f, 6); };

    // flattened dead thatch
    scatter(u, v, 36, 36, 1, 1, 0x11u, n, [&](float dx, float dy, uint32_t h) {
        float lx, ly, t;
        rotate(dx, dy, rnd(h, 3) * TAU, lx, ly);
        const float p = capsule(lx, ly, 0.35f + 0.35f * rnd(h, 4), 0.035f, 0.012f, &t);
        if (p <= 0) return;
        const Col straw = rnd(h, 5) < 0.6f ? Col{0.21f, 0.17f, 0.085f} : Col{0.14f, 0.125f, 0.09f};
        place(s, 0.14f + 0.08f * rnd(h, 6) + 0.05f * p, straw * (0.7f + 0.45f * rnd(h, 7)), 0.72f);
    });
    // living blades seen from above, leaning in loosely clumped directions
    scatter(u, v, 48, 48, 8, 1, 0x12u, n, [&](float dx, float dy, uint32_t h) {
        const float cu = u + dx / 48.0f, cv = v + dy / 48.0f;  // element position (approx.) for clumping
        if (rnd(h, 9) > density(u - dx / 48.0f, v - dy / 48.0f)) return;
        float lx, ly, t;
        const float clump = n.gradient(cu * 12.0f, cv * 12.0f, 12) * 3.0f;
        rotate(dx, dy, clump + (rnd(h, 3) - 0.5f) * 2.4f, lx, ly);
        const float len = 0.2f + 0.35f * rnd(h, 4);
        const float p = capsule(lx - len, ly, len, 0.05f, 0.012f, &t);
        if (p <= 0) return;
        static const Col greens[4] = {{0.045f, 0.10f, 0.022f}, {0.06f, 0.125f, 0.03f}, {0.085f, 0.135f, 0.035f}, {0.05f, 0.085f, 0.03f}};
        Col c = greens[hash2(h, 8, 1) & 3] * (0.75f + 0.45f * rnd(h, 5));
        c = mixc(c, Col{0.17f, 0.155f, 0.065f}, sstep(0.55f, 1.0f, t) * 0.45f * rnd(h, 6));  // drying tips
        c = c * (0.8f + 0.2f * p);                                                           // rounded blade
        place(s, 0.32f + 0.45f * rnd(h, 7) + 0.07f * p - 0.1f * t, c, 0.55f);
    });
    // occasional clover clusters
    scatter(u, v, 20, 20, 1, 1, 0x13u, n, [&](float dx, float dy, uint32_t h) {
        if (rnd(h, 9) > 0.12f) return;
        const float r = 0.08f + 0.04f * rnd(h, 4);
        for (int k = 0; k < 3; ++k) {
            const float a = rnd(h, 3) * TAU + float(k) * TAU / 3;
            const float ox = dx - std::cos(a) * r * 1.1f, oy = dy - std::sin(a) * r * 1.1f;
            const float d = (ox * ox + oy * oy) / (r * r);
            if (d < 1) place(s, 0.62f + 0.1f * (1 - d), Col{0.04f, 0.085f, 0.025f} * (0.85f + 0.3f * rnd(h, 5 + k)), 0.5f);
        }
    });
    s.ao = mixf(0.55f, 1.0f, sat(s.h * 1.5f));
    return out(s);
}

MaterialSample forest(float u, float v, const TexNoise& n) {
    Surf s;
    const float base = n.gfbm(u, v, 6, 6);
    s.a = mixc(Col{0.032f, 0.023f, 0.016f}, Col{0.062f, 0.043f, 0.028f}, sat(base * 0.6f + 0.5f));
    s.h = 0.05f + 0.05f * base;
    s.rough = 0.9f;
    // moss cushions
    const float mossMask = sstep(0.22f, 0.36f, n.gfbm(u + 0.31f, v + 0.77f, 5, 6) + 0.12f * n.gfbm(u, v, 40, 2));
    if (mossMask > 0) {
        const float fluff = n.gfbm(u, v, 64, 3);
        const Col moss = mixc(Col{0.04f, 0.055f, 0.018f}, Col{0.075f, 0.095f, 0.028f}, sat(fluff + 0.5f));
        place(s, 0.08f + mossMask * (0.22f + 0.08f * fluff), moss, 0.88f, 0.03f);
    }
    // spruce needle litter
    scatter(u, v, 56, 56, 6, 1, 0x21u, n, [&](float dx, float dy, uint32_t h) {
        float lx, ly;
        rotate(dx, dy, rnd(h, 3) * TAU, lx, ly);
        const float p = capsule(lx, ly, 0.13f + 0.08f * rnd(h, 4), 0.03f, 0.018f);
        if (p <= 0) return;
        const float k = rnd(h, 5);
        const Col c = k < 0.45f ? Col{0.14f, 0.07f, 0.03f} : k < 0.8f ? Col{0.07f, 0.042f, 0.024f} : Col{0.1f, 0.08f, 0.055f};
        place(s, 0.2f + 0.3f * rnd(h, 6) + 0.04f * p, c * (0.75f + 0.4f * rnd(h, 7)), 0.62f);
    });
    // fallen birch leaves
    scatter(u, v, 10, 10, 2, 1, 0x22u, n, [&](float dx, float dy, uint32_t h) {
        if (rnd(h, 9) > 0.4f) return;
        float lx, ly, a = 0, x = 0;
        rotate(dx, dy, rnd(h, 3) * TAU, lx, ly);
        const float len = 0.1f + 0.06f * rnd(h, 4);
        const float lh = leafShape(lx, ly, len, len * 0.62f, 0.05f, &a, &x);
        if (lh <= 0) return;
        const float k = rnd(h, 5);
        Col c = k < 0.15f ? Col{0.3f, 0.21f, 0.05f} : k < 0.5f ? Col{0.2f, 0.1f, 0.035f} : Col{0.085f, 0.055f, 0.032f};
        c = c * (0.8f + 0.35f * rnd(h, 6)) * (1 - 0.25f * sstep(0.85f, 1.0f, std::abs(a)));  // darker, drier rim
        c = mixc(c, Col{0.06f, 0.04f, 0.025f}, sstep(0.55f, 0.75f, n.gradient(u * 90, v * 90, 90)) * 0.5f);  // decay spots
        place(s, 0.35f + 0.25f * rnd(h, 7) + 0.08f * lh, c, 0.6f);
    });
    // twigs
    scatter(u, v, 6, 6, 1, 1, 0x23u, n, [&](float dx, float dy, uint32_t h) {
        if (rnd(h, 9) > 0.6f) return;
        float lx, ly;
        rotate(dx, dy, rnd(h, 3) * TAU, lx, ly);
        ly += 0.03f * std::sin(lx * 9.0f + rnd(h, 8) * TAU);  // crooked
        const float p = capsule(lx, ly, 0.25f + 0.3f * rnd(h, 4), 0.016f, 0.009f);
        if (p <= 0) return;
        const float bark = 0.8f + 0.3f * n.gradient(u * 400, v * 400, 400);
        place(s, 0.72f + 0.12f * p, Col{0.09f, 0.07f, 0.05f} * bark * p, 0.8f);
    });
    // pebbles and spruce cones
    scatter(u, v, 16, 16, 1, 1, 0x24u, n, [&](float dx, float dy, uint32_t h) {
        const float k = rnd(h, 9);
        if (k < 0.08f) {
            const float d = pebble(dx, dy, 0.14f + 0.14f * rnd(h, 4), h);
            if (d > 0) place(s, 0.25f + 0.45f * d, Col{0.11f, 0.105f, 0.095f} * (0.75f + 0.4f * rnd(h, 5)) * (0.6f + 0.4f * d), 0.7f);
        } else if (k < 0.16f) {
            float lx, ly, t;
            rotate(dx, dy, rnd(h, 3) * TAU, lx, ly);
            const float p = capsule(lx, ly, 0.22f, 0.07f, 0.05f, &t);
            if (p <= 0) return;
            const float scales = 0.5f + 0.5f * std::sin(t * 30.0f + std::abs(ly) * 60.0f);  // overlapping cone scales
            place(s, 0.55f + 0.3f * p + 0.04f * scales, Col{0.15f, 0.08f, 0.04f} * (0.6f + 0.4f * scales), 0.75f);
        }
    });
    s.ao = mixf(0.45f, 1.0f, sat(s.h * 1.6f));
    return out(s);
}

MaterialSample rock(float u, float v, const TexNoise& n) {
    // big blocks with individually tilted faces (facets), separated by eroded joints
    const float wx = n.gfbm(u, v, 3, 4) * 0.05f, wy = n.gfbm(u + 0.43f, v + 0.17f, 3, 4) * 0.05f;
    float d1 = 9, d2 = 9, fx = 0, fy = 0;
    uint32_t id = 0;
    scatter(u + wx, v + wy, 3, 3, 1, 1, 0x30u, n, [&](float dx, float dy, uint32_t h) {
        const float d = std::sqrt(dx * dx + dy * dy);
        if (d < d1) {
            d2 = d1;
            d1 = d, id = h, fx = dx, fy = dy;
        } else if (d < d2) {
            d2 = d;
        }
    });
    const float joint = sstep(0.05f, 0.0f, d2 - d1) * sstep(-0.35f, 0.1f, n.gfbm(u * 1.0f + 0.2f, v, 5, 4));  // joints fade in and out
    const float facet = (rnd(id, 3) - 0.5f) * 0.5f * fx + (rnd(id, 4) - 0.5f) * 0.5f * fy;  // tilted block face
    float g1, g2;
    uint32_t id2;
    n.voronoi(u + wx * 2.0f, v + wy * 2.0f, 11, g1, g2, id2);
    const float fine = sstep(0.025f, 0.0f, g2 - g1) * sstep(0.1f, 0.4f, n.gfbm(u, v, 4, 3));  // only some secondary cracks
    const float body = n.gfbm(u + wx, v + wy, 6, 6, 0.55f);
    const float ridged = 1 - std::abs(n.gfbm(u + 0.7f, v, 10, 4));
    const float grain = n.gfbm(u, v, 128, 3);

    Surf s;
    s.h = 0.52f + facet + 0.12f * (rnd(id, 1) - 0.5f) + 0.12f * body + 0.06f * ridged + 0.02f * grain - 0.4f * joint - 0.1f * fine;
    const Col cool{0.19f, 0.19f, 0.185f}, warm{0.24f, 0.21f, 0.175f};
    Col c = mixc(cool, warm, sat(0.5f + 0.8f * (rnd(id, 2) - 0.5f) + 0.5f * n.gfbm(u, v, 2, 3)));
    c = c * (0.85f + 0.25f * body + 0.1f * ridged);
    const float speck = n.value(u * 340.0f, v * 340.0f, 340);
    c = mixc(c, Col{0.08f, 0.08f, 0.08f}, sstep(0.8f, 0.88f, speck) * 0.5f);
    c = mixc(c, Col{0.33f, 0.32f, 0.3f}, sstep(0.2f, 0.12f, speck) * 0.35f);
    // stains below joints, dark moist joint interiors
    const float streak = sstep(0.15f, 0.55f, n.gfbm2(u, v, 20, 3, 3)) * sstep(0.3f, 0.0f, d2 - d1);
    c = mixc(c, Col{0.2f, 0.12f, 0.065f}, streak * 0.35f);
    c = mixc(c, Col{0.08f, 0.076f, 0.07f}, sat(sstep(0.3f, 1.0f, joint) * 0.8f + fine * 0.4f));
    s.a = c;
    s.rough = mixf(0.6f, 0.9f, sat(joint + 0.4f * (1 - ridged) + 0.2f * grain));
    // lichen colonies: irregular, granular, on exposed upper faces
    const float colony = sstep(0.18f, 0.3f, n.gfbm(u + 0.9f, v + 0.4f, 6, 5) + 0.15f * facet) * (1 - joint);
    if (colony > 0) {
        const float gran = sstep(0.35f, 0.6f, n.value(u * 600, v * 600, 600));
        const Col lich = mixc(Col{0.3f, 0.32f, 0.25f}, Col{0.2f, 0.23f, 0.15f}, sat(n.gfbm(u, v, 30, 2) + 0.5f));
        s.a = mixc(s.a, lich, colony * (0.55f + 0.35f * gran));
        s.rough = mixf(s.rough, 0.9f, colony);
        s.h += 0.01f * colony * gran;
    }
    s.ao = 1 - joint * 0.5f;
    return out(s);
}

MaterialSample sand(float u, float v, const TexNoise& n) {
    // asymmetric wind ripples (gentle stoss, steep lee), wandering direction and strength
    const float warp = n.gfbm(u, v, 3, 3);
    const float phase = (u * 0.94f + v * 0.34f) * 22.0f + warp * 2.5f;
    const float p = phase - std::floor(phase);
    const float ripple = p < 0.72f ? sstep(0.0f, 0.72f, p) : sstep(1.0f, 0.72f, p);
    const float strength = sstep(-0.3f, 0.4f, n.gfbm(u + 0.5f, v, 2, 3));
    const float grain = n.gfbm(u, v, 256, 2);
    Surf s;
    s.h = 0.35f + 0.3f * ripple * strength + 0.04f * grain + 0.1f * n.gfbm(u, v, 2, 3);
    const float speck = n.value(u * 512, v * 512, 512);
    Col c{0.47f, 0.39f, 0.27f};
    c = mixc(c, Col{0.16f, 0.14f, 0.12f}, sstep(0.82f, 0.9f, speck) * 0.6f);  // dark mineral grains
    c = mixc(c, Col{0.5f, 0.33f, 0.2f}, sstep(0.18f, 0.1f, speck) * 0.5f);    // reddish feldspar
    c = c * (0.9f + 0.12f * grain + 0.06f * ripple);
    // damp patches are darker and smoother
    const float damp = sstep(0.0f, 0.6f, n.gfbm(u + 0.2f, v + 0.6f, 2, 3));
    s.a = c * mixf(1.0f, 0.78f, damp);
    s.rough = mixf(0.9f, 0.65f, damp);
    // shell fragments and small pebbles
    scatter(u, v, 14, 14, 1, 1, 0x41u, n, [&](float dx, float dy, uint32_t h) {
        if (rnd(h, 9) > 0.2f) return;
        const float d = pebble(dx, dy, 0.06f + 0.08f * rnd(h, 4), h);
        if (d <= 0) return;
        const Col pc = rnd(h, 5) < 0.4f ? Col{0.62f, 0.58f, 0.52f} : Col{0.2f, 0.18f, 0.16f} * (0.8f + 0.5f * rnd(h, 6));
        place(s, s.h + 0.05f + 0.15f * d, pc, 0.6f);
    });
    s.ao = mixf(0.8f, 1.0f, ripple);
    return out(s);
}

MaterialSample snow(float u, float v, const TexNoise& n) {
    const float drift = n.gfbm(u, v, 2, 5);
    // wind-carved sastrugi: sharp ridges stretched across the wind
    const float sastrugi = 1 - std::abs(n.gfbm2(u, v, 3, 14, 3));
    const float micro = n.gfbm(u, v, 128, 2);
    Surf s;
    s.h = 0.5f + 0.25f * drift + 0.1f * sastrugi * sstep(-0.2f, 0.4f, drift) + 0.015f * micro;
    const float old = sstep(0.25f, 0.55f, n.gfbm(u + 0.3f, v + 0.1f, 3, 4));
    s.a = mixc(Col{0.86f, 0.88f, 0.92f}, Col{0.74f, 0.75f, 0.76f}, old * 0.6f) * (0.97f + 0.03f * micro);
    // ice crystals: rare very smooth texels sparkle in the sun
    const float sparkle = n.value(u * 700, v * 700, 700);
    s.rough = sparkle > 0.93f ? 0.08f : mixf(0.5f, 0.68f, old);
    s.ao = 1;
    return out(s);
}

// ===================================================================================== vegetation

MaterialSample bark(float u, float v, const TexNoise& n) {
    // spruce: small overlapping scales that lift at their lower edge; ~3.3x denser along v because the
    // trunk UVs are stretched
    Surf s;
    const float fibers = n.gfbm2(u, v, 32, 6, 3);
    s.a = Col{0.035f, 0.027f, 0.022f};  // dark crevice between scales
    s.h = 0.1f + 0.05f * fibers;
    s.rough = 0.95f;
    scatter(u, v, 14, 46, 2, 1, 0x51u, n, [&](float dx, float dy, uint32_t h) {
        const float ex = dx * 0.85f, ey = dy * 1.05f;
        const float r = 0.62f + 0.2f * rnd(h, 5);
        const float d = std::sqrt(ex * ex + ey * ey) / r;
        if (d >= 1) return;
        // plate rises towards its lower (v-) edge where it overlaps the next scale
        const float lift = 0.3f + 0.25f * rnd(h, 3) + 0.18f * sat(-dy) + 0.06f * (1 - d * d);
        const Col tone = mixc(Col{0.13f, 0.075f, 0.05f}, Col{0.15f, 0.125f, 0.105f}, rnd(h, 4));
        place(s, lift, tone * (0.8f + 0.25f * fibers) * mixf(1.0f, 0.75f, d * d), 0.78f, 0.02f);
    });
    const float lichen = sstep(0.3f, 0.5f, n.gfbm2(u + 0.3f, v, 3, 8, 4)) * sstep(0.2f, 0.4f, s.h);
    s.a = mixc(s.a, Col{0.2f, 0.22f, 0.16f}, lichen * 0.6f);
    s.ao = mixf(0.4f, 1.0f, sat(s.h * 1.6f));
    return out(s);
}

MaterialSample birch(float u, float v, const TexNoise& n) {
    Surf s;
    const float base = n.gfbm2(u, v, 4, 9, 4);
    s.a = mixc(Col{0.66f, 0.65f, 0.61f}, Col{0.74f, 0.71f, 0.66f}, sat(base + 0.5f));
    s.h = 0.5f + 0.05f * base;
    s.rough = 0.62f;
    // papery peeling bands with warm tan under-bark
    const float peel = sstep(0.32f, 0.38f, n.gfbm2(u, v, 3, 20, 3));
    s.a = mixc(s.a, Col{0.5f, 0.38f, 0.26f}, peel * 0.6f);
    s.h += 0.04f * peel;
    // horizontal lenticels (dark dashes around the trunk)
    scatter(u, v, 9, 40, 1, 1, 0x61u, n, [&](float dx, float dy, uint32_t h) {
        if (rnd(h, 9) > 0.55f) return;
        const float p = capsule(dx, dy * 0.3f, 0.12f + 0.2f * rnd(h, 4), 0.04f, 0.03f);
        if (p > 0) place(s, s.h - 0.15f * p + 0.3f, Col{0.11f, 0.09f, 0.08f} * (0.7f + 0.5f * rnd(h, 5)), 0.85f, 0.02f);
    });
    // black fissured patches (older bark, branch scars)
    const float black = sstep(0.28f, 0.36f, n.gfbm2(u + 0.6f, v + 0.2f, 2, 7, 5));
    if (black > 0) {
        const float fiss = 1 - std::abs(n.gfbm2(u, v, 18, 12, 3));
        s.a = mixc(s.a, Col{0.05f, 0.045f, 0.04f} * (0.8f + 0.4f * fiss), black);
        s.h = mixf(s.h, 0.3f + 0.5f * fiss, black);
        s.rough = mixf(s.rough, 0.9f, black);
    }
    s.ao = mixf(0.6f, 1.0f, sat(s.h));
    return out(s);
}

/** Spruce branch card (alpha-tested): curved main stem, alternating side shoots, dense needles. */
MaterialSample needles(float u, float v, const TexNoise& n) {
    Surf s;
    s.alpha = 0;
    s.h = 0;
    s.a = Col{0.03f, 0.06f, 0.03f};  // colour behind the cutout (bleeds into mips): average needle colour
    s.rough = 0.6f;
    struct Shoot {
        float x0, y0, x1, y1, needle;
    };
    Shoot shoots[19];
    int count = 0;
    shoots[count++] = {0.5f, 0.0f, 0.5f, 0.97f, 0.05f};
    for (int i = 0; i < 18; ++i) {
        const float y = 0.06f + 0.05f * float(i);
        const float side = (i & 1) ? 1.0f : -1.0f;
        const float len = 0.62f * (1.0f - y * 0.55f) * (0.85f + 0.3f * rnd(hash2(n.seed, i, 1), 1));
        const float ang = 0.9f + 0.3f * rnd(hash2(n.seed, i, 2), 1);  // from the stem axis
        shoots[count++] = {0.5f, y, std::clamp(0.5f + side * std::sin(ang) * len, 0.04f, 0.96f), y + std::cos(ang) * len, 0.045f};
    }
    for (int k = 0; k < count; ++k) {
        const Shoot& st = shoots[k];
        const float sx = st.x1 - st.x0, sy = st.y1 - st.y0, slen = std::sqrt(sx * sx + sy * sy);
        const float dirX = sx / slen, dirY = sy / slen;
        const float px = u - st.x0, py = v - st.y0;
        const float along = px * dirX + py * dirY, perp = -px * dirY + py * dirX;
        if (along < -st.needle || along > slen + st.needle || std::abs(perp) > st.needle * 1.2f) continue;  // cheap reject
        const float taper = 1.0f - 0.45f * sat(along / slen);
        // woody axis
        const float wood = capsule(along - slen * 0.5f, perp, slen * 0.5f, k == 0 ? 0.009f : 0.0045f, 0.002f);
        if (wood > 0) {
            s.alpha = 1;
            place(s, 0.35f + 0.1f * wood, Col{0.13f, 0.075f, 0.04f} * (0.7f + 0.3f * wood), 0.75f);
        }
        // dense core of overlapping needles (keeps the silhouette full at a distance)
        const float coreW = st.needle * 0.55f * taper * (0.8f + 0.3f * n.gradient(u * 60, v * 60, 60));
        if (along > 0 && along < slen && std::abs(perp) < coreW) {
            s.alpha = 1;
            place(s, 0.3f + 0.2f * (1 - std::abs(perp) / coreW), Col{0.014f, 0.032f, 0.018f} * (0.8f + 0.3f * n.value(u * 300, v * 300, 300)), 0.8f, 0.05f);
        }
        // individual needles: three rows per side leaving the axis forward at different angles
        const float spacing = 0.0075f;
        const int i0 = std::max(0, int(std::floor((along - st.needle) / spacing))), i1 = int(std::ceil(along / spacing));
        for (int i = i0; i <= i1; ++i) {
            const float t = float(i) * spacing;
            if (t > slen) break;
            const uint32_t h = hash2(n.seed, k * 1009 + i, 7);
            for (int r = 0; r < 6; ++r) {
                const float side = (r & 1) ? 1.0f : -1.0f;
                const float ang = (0.45f + 0.28f * float(r >> 1) + 0.2f * rnd(h, r)) * side;
                const float lenN = st.needle * (0.7f + 0.35f * rnd(h, r + 10)) * taper;
                const float ax = dirX * std::cos(ang) - dirY * std::sin(ang), ay = dirX * std::sin(ang) + dirY * std::cos(ang);
                const float qx = u - (st.x0 + dirX * t), qy = v - (st.y0 + dirY * t);
                const float nl = qx * ax + qy * ay, np = -qx * ay + qy * ax;
                const float p = capsule(nl - lenN * 0.5f, np, lenN * 0.5f, 0.0038f, 0.0022f);
                if (p <= 0) continue;
                s.alpha = 1;
                const float fresh = sstep(0.65f, 1.0f, t / slen) * 0.7f;  // light new growth at the tips
                Col c = mixc(Col{0.016f, 0.038f, 0.02f}, Col{0.05f, 0.09f, 0.03f}, fresh) * (0.75f + 0.45f * rnd(h, r + 20));
                place(s, 0.45f + 0.45f * rnd(h, r + 30) + 0.08f * p, c * (0.7f + 0.3f * p), 0.75f);
            }
        }
    }
    s.ao = mixf(0.45f, 1.0f, sat(s.h));
    return outCutout(s);
}

/** Birch leaf cluster card (alpha-tested): forked twigs with alternating serrated leaves on petioles. */
MaterialSample leaves(float u, float v, const TexNoise& n) {
    Surf s;
    s.alpha = 0;
    s.h = 0;
    s.a = Col{0.06f, 0.11f, 0.03f};
    s.rough = 0.5f;
    const float twigs[3][4] = {{0.5f, 0.0f, 0.52f, 0.86f}, {0.5f, 0.28f, 0.16f, 0.8f}, {0.51f, 0.42f, 0.86f, 0.9f}};
    for (int k = 0; k < 3; ++k) {
        const float x0 = twigs[k][0], y0 = twigs[k][1], x1 = twigs[k][2], y1 = twigs[k][3];
        const float sx = x1 - x0, sy = y1 - y0, slen = std::sqrt(sx * sx + sy * sy);
        const float dirX = sx / slen, dirY = sy / slen, ang0 = std::atan2(dirY, dirX);
        float lx, ly;
        rotate(u - (x0 + x1) * 0.5f, v - (y0 + y1) * 0.5f, ang0, lx, ly);
        const float w = capsule(lx, ly, slen * 0.5f, k == 0 ? 0.007f : 0.005f, 0.0025f);
        if (w > 0) {
            s.alpha = 1;
            place(s, 0.3f + 0.1f * w, Col{0.13f, 0.09f, 0.07f}, 0.75f);
        }
        const int leavesOnTwig = k == 0 ? 10 : 8;
        for (int i = 0; i < leavesOnTwig; ++i) {
            const uint32_t h = hash2(n.seed ^ 777u, k, i);
            const float t = (0.12f + 0.88f * (float(i) + 0.5f * rnd(h, 1)) / float(leavesOnTwig)) * slen;
            const float side = (i & 1) ? 1.0f : -1.0f;
            const float ang = ang0 + side * (0.55f + 0.6f * rnd(h, 2));
            const float len = (0.1f + 0.045f * rnd(h, 3)) * (1.0f - 0.3f * t / slen);
            const float pet = 0.025f + 0.02f * rnd(h, 4);
            const float bx = x0 + dirX * t, by = y0 + dirY * t;
            const float cx = bx + std::cos(ang) * (pet + len), cy = by + std::sin(ang) * (pet + len);
            float px, py;
            rotate(u - (bx + std::cos(ang) * pet * 0.5f), v - (by + std::sin(ang) * pet * 0.5f), ang, px, py);
            if (capsule(px, py, pet * 0.5f, 0.0035f, 0.0025f) > 0) {
                s.alpha = 1;
                place(s, 0.35f, Col{0.09f, 0.1f, 0.04f}, 0.6f);
            }
            float a = 0, x = 0;
            rotate(u - cx, v - cy, ang, lx, ly);
            const float lh = leafShape(lx, ly, len, len * 0.66f, 0.06f, &a, &x);
            if (lh <= 0) continue;
            s.alpha = 1;
            const float kc = rnd(h, 5);
            Col c = kc < 0.7f ? Col{0.055f, 0.115f, 0.028f} : kc < 0.94f ? Col{0.085f, 0.145f, 0.035f} : Col{0.2f, 0.17f, 0.04f};
            c = c * (0.8f + 0.35f * rnd(h, 6));
            const float vein = std::exp(-a * a * 120.0f) * sstep(1.0f, 0.6f, x) +
                               0.5f * sstep(0.04f, 0.0f, std::abs(std::sin((x * 7.0f - std::abs(a) * 2.2f) * TAU * 0.5f)));
            c = mixc(c, c * 1.45f, sat(vein) * 0.5f);
            place(s, 0.45f + 0.45f * rnd(h, 7) + 0.1f * lh, c, 0.45f);
        }
    }
    s.ao = mixf(0.6f, 1.0f, sat(s.h));
    return outCutout(s);
}

MaterialSpec spec(const char* name, MaterialRecipe r, uint32_t seed, float normalStrength, float ao, bool cutout = false,
                  bool supersample = false) {
    MaterialSpec s;
    s.name = name;
    s.recipe = std::move(r);
    s.seed = seed;
    s.normalStrength = normalStrength;
    s.aoStrength = ao;
    s.cutout = cutout;
    s.supersample = supersample;
    return s;
}
std::vector<MaterialPixels> build(JobSystem& jobs, int size, const std::vector<MaterialSpec>& specs) {
    std::vector<MaterialPixels> res;
    for (MaterialSpec s : specs) {
        s.supersample = false;  // runtime fallback: favour startup time
        res.push_back(toPixels(synthesizeField(jobs, size, s)));
    }
    return res;
}

}  // namespace

std::vector<MaterialSpec> terrainMaterialSpecs(uint32_t seed) {
    std::vector<MaterialSpec> s(TERRAIN_LAYERS);
    s[T_GRASS] = spec("grass", grass, seed + 1, 3.0f, 0.7f, false, true);
    s[T_FOREST] = spec("forest", forest, seed + 2, 6.0f, 0.9f, false, true);
    s[T_ROCK] = spec("rock", rock, seed + 3, 9.0f, 0.9f);
    s[T_SAND] = spec("sand", sand, seed + 4, 2.5f, 0.4f);
    s[T_SNOW] = spec("snow", snow, seed + 5, 4.5f, 0.35f);
    return s;
}

std::vector<MaterialSpec> vegetationMaterialSpecs(uint32_t seed) {
    std::vector<MaterialSpec> s(VEGETATION_LAYERS);
    s[V_BARK] = spec("bark", bark, seed + 11, 7.0f, 0.8f);
    s[V_NEEDLES] = spec("needles", needles, seed + 12, 3.0f, 0.0f, true, true);
    s[V_LEAVES] = spec("leaves", leaves, seed + 13, 3.0f, 0.0f, true, true);
    s[V_BIRCH] = spec("birch", birch, seed + 14, 4.0f, 0.5f);
    return s;
}

std::vector<MaterialPixels> buildTerrainMaterials(JobSystem& jobs, int size, uint32_t seed) {
    return build(jobs, size, terrainMaterialSpecs(seed));
}
std::vector<MaterialPixels> buildVegetationMaterials(JobSystem& jobs, int size, uint32_t seed) {
    return build(jobs, size, vegetationMaterialSpecs(seed));
}

}  // namespace game
