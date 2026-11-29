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

// ===================================================================================== characters
//
// Tileable detail for character surfaces, sampled triplanar in bind space (cloth, leather, metal,
// rubber) or in the body's UVs (skin pores). These are not colours but modulations of the palette:
// albedo is a multiplier x0.5 (0.5 = unchanged), alpha a roughness offset around 0.5, height and AO as
// usual. Real-world tile sizes are set per slot (appearance.cpp); element counts below assume them.

/** Modulation sample: albedo multiplier, roughness offset. */
MaterialSample outMod(Col mul, float roughOffset, float h, float ao) {
    return {mul.r * 0.5f, mul.g * 0.5f, mul.b * 0.5f, 0.5f + roughOffset, sat(h), sat(ao)};
}

/**
 * Woven cloth with `threads` warp and weft threads per tile. twill = false: plain weave (canvas, linen),
 * true: 2/1 twill (diagonal ribs: denim, gabardine). Threads undulate over and under each other, are
 * slightly irregular (thickness, slubs, waviness), twisted from plies and carry fuzz.
 */
MaterialSample weave(float u, float v, const TexNoise& n, int threads, bool twill) {
    const float N = float(threads);
    // waviness: threads are never perfectly straight
    const float x = u * N + 0.07f * n.gradient(v * 4.0f, u * 4.0f, 4), y = v * N + 0.07f * n.gradient(u * 4.0f + 1.7f, v * 4.0f, 4);
    const int i = int(std::floor(x)), j = int(std::floor(y));
    const float fx = x - float(i) - 0.5f, fy = y - float(j) - 0.5f;
    // thread ids wrapped into the tile (waviness pushes x, y slightly outside [0, N))
    const int wi = ((i % threads) + threads) % threads, wj = ((j % threads) + threads) % threads;
    auto warpTop = [&](int ci, int cj) {
        const int ti = ((ci % threads) + threads) % threads, tj = ((cj % threads) + threads) % threads;
        return twill ? ((ti + tj) % 3) < 2 : ((ti + tj) & 1) == 0;  // twill: warp over two, under one
    };
    auto thick = [&](int k, int salt) { return 1.0f + 0.14f * (rnd(hash2(n.seed, k, salt), 1) - 0.5f); };
    auto level = [&](bool warp) {  // +1 on top at the cell centre, cosine transitions to the neighbour cell
        const float f = warp ? fy : fx;
        const int k = f < 0 ? -1 : 1;
        const float a = warp ? (warpTop(i, j) ? 1.0f : -1.0f) : (warpTop(i, j) ? -1.0f : 1.0f);
        const float b = warp ? (warpTop(i, j + k) ? 1.0f : -1.0f) : (warpTop(i + k, j) ? -1.0f : 1.0f);
        return mixf(a, b, 0.5f * (1.0f - std::cos(3.14159265f * std::abs(f))));
    };
    // warp: runs along v at column i; weft: along u at row j
    const float slubW = 0.06f * n.gradient(float(wi) * 3.1f, v * 8.0f, 1000, 8);
    const float slubF = 0.06f * n.gradient(u * 8.0f, float(wj) * 3.1f, 8, 1000);
    const float hwW = 0.43f * thick(wi, 11) + slubW, hwF = 0.43f * thick(wj, 12) + slubF;
    const float cw = std::sqrt(std::max(0.0f, 1.0f - (fx / hwW) * (fx / hwW)));
    const float cf = std::sqrt(std::max(0.0f, 1.0f - (fy / hwF) * (fy / hwF)));
    const float lw = level(true), lf = level(false);
    // twisted plies: slanted ridges across each thread
    const float plyW = 0.5f + 0.5f * std::cos(TAU * (fx / hwW * 0.9f + y * 2.0f));
    const float plyF = 0.5f + 0.5f * std::cos(TAU * (fy / hwF * 0.9f + x * 2.0f));
    const float hW = cw > 0 ? 0.42f + 0.2f * lw + 0.3f * cw + 0.04f * plyW * cw : 0.0f;
    const float hF = cf > 0 ? 0.42f + 0.2f * lf + 0.3f * cf + 0.04f * plyF * cf : 0.0f;
    const bool onWarp = hW >= hF;
    const float fuzz = n.gfbm(u, v, threads * 4, 3);
    float h = std::max({hW, hF, 0.12f}) + 0.02f * fuzz;
    // yarn-dyed look: warp a little darker than weft (strongest in twill), every thread its own shade
    const float shade = 1.0f + 0.1f * (rnd(hash2(n.seed, onWarp ? wi : wj, onWarp ? 21 : 22), 2) - 0.5f);
    const float tone = twill ? (onWarp ? 0.9f : 1.12f) : (onWarp ? 0.97f : 1.03f);
    const float crossing = onWarp ? cw : cf;
    const float gap = sstep(0.25f, 0.0f, std::max(cw, cf));
    const float lw01 = (onWarp ? lw : lf) * 0.5f + 0.5f;
    const float m = shade * tone * (0.82f + 0.18f * std::sqrt(crossing)) * (0.92f + 0.08f * lw01) * (1.0f - 0.35f * gap) * (1.0f + 0.05f * fuzz);
    return outMod(Col{m, m, m}, 0.06f * gap + 0.04f * fuzz, h, 1.0f - 0.45f * gap - 0.15f * (1.0f - lw01));
}

MaterialSample canvasWeave(float u, float v, const TexNoise& n) { return weave(u, v, n, 32, false); }
MaterialSample twillWeave(float u, float v, const TexNoise& n) { return weave(u, v, n, 48, true); }

/** Full-grain leather: pebbled grain cells, a few bending creases, sparse pores, burnished tops. */
MaterialSample leather(float u, float v, const TexNoise& n) {
    const float wx = 0.012f * n.gfbm(u, v, 8, 3), wy = 0.012f * n.gfbm(u + 0.5f, v + 0.3f, 8, 3);
    float f1, f2, g1, g2;
    uint32_t id, id2;
    n.voronoi(u + wx, v + wy, 44, f1, f2, id);
    TexNoise n2{n.seed ^ 0x77u};
    n2.voronoi(u + wx * 1.5f, v + wy * 1.5f, 90, g1, g2, id2);
    const float edge = sstep(0.0f, 0.22f, f2 - f1), edge2 = sstep(0.0f, 0.18f, g2 - g1);
    const float pebble = 0.65f * std::sqrt(edge) + 0.35f * std::sqrt(edge2);
    // creases: elongated ridged-noise lines where the hide was bent
    const float cr = 1.0f - std::abs(n.gfbm2(u + 0.13f, v, 3, 7, 4));
    const float crease = std::pow(sat(cr), 10.0f) * sstep(-0.2f, 0.4f, n.gfbm(u, v, 3, 2));
    const float pore = sstep(0.86f, 0.95f, n.value(u * 300.0f, v * 300.0f, 300)) * edge;
    const float mottle = n.gfbm(u + 0.3f, v + 0.9f, 5, 4);
    const float h = 0.55f + 0.18f * pebble + 0.03f * (rnd(id, 3) - 0.5f) - 0.3f * crease - 0.12f * pore + 0.04f * mottle;
    const float m = (0.78f + 0.24f * pebble) * (1.0f - 0.3f * crease) * (1.0f + 0.12f * mottle) * (1.0f - 0.2f * pore);
    const float rough = -0.1f * pebble + 0.04f + 0.18f * crease + 0.05f * pore;
    return outMod(Col{m, m * 0.98f, m * 0.96f}, rough, h, 1.0f - 0.4f * (1.0f - pebble) - 0.4f * crease);
}

/** Brushed steel: fine directional grooves, random scratches, a few dings, fingerprint smudges. */
MaterialSample brushedMetal(float u, float v, const TexNoise& n) {
    const float brush = n.gfbm2(u, v, 3, 384, 2) * 0.7f + n.gfbm2(u + 0.3f, v, 12, 192, 2) * 0.3f;
    Surf s;
    s.h = 0.6f + 0.035f * brush;
    float scratch = 0;
    scatter(u, v, 8, 8, 6, 2, 0x51u, n, [&](float dx, float dy, uint32_t h) {
        float lx, ly;
        const float ang = rnd(h, 3) < 0.6f ? (rnd(h, 4) - 0.5f) * 0.5f : rnd(h, 4) * TAU;  // mostly along the brushing
        rotate(dx, dy, ang, lx, ly);
        const float len = rnd(h, 5) < 0.7f ? 0.08f + 0.3f * rnd(h, 8) : 0.4f + 1.2f * rnd(h, 8);
        const float c = capsule(lx, ly, len, 0.004f + 0.006f * rnd(h, 6), 0.002f);
        scratch = std::max(scratch, c * (0.25f + 0.75f * rnd(h, 7) * rnd(h, 7)));
    });
    float ding = 0;
    scatter(u, v, 4, 4, 1, 1, 0x52u, n, [&](float dx, float dy, uint32_t h) {
        if (rnd(h, 9) > 0.5f) return;
        ding = std::max(ding, pebble(dx, dy, 0.06f + 0.06f * rnd(h, 4), h));
    });
    const float smudge = sstep(0.1f, 0.5f, n.gfbm(u, v, 4, 4));
    const float h = s.h - 0.1f * scratch - 0.15f * ding;
    const float m = 1.0f + 0.04f * brush + 0.12f * scratch;
    return outMod(Col{m, m, m}, 0.04f * brush + 0.08f * scratch + 0.1f * smudge - 0.05f, h, 1.0f - 0.2f * scratch);
}

/** Hammered brass: overlapping shallow hammer dents, polished high points, patina mottling. */
MaterialSample hammeredBrass(float u, float v, const TexNoise& n) {
    const float wx = 0.02f * n.gfbm(u, v, 4, 3), wy = 0.02f * n.gfbm(u + 0.4f, v + 0.7f, 4, 3);
    float f1, f2;
    uint32_t id;
    n.voronoi(u + wx, v + wy, 13, f1, f2, id);
    const float dent = sat(f1 / 0.75f);
    const float ridge = sstep(0.12f, 0.0f, f2 - f1);
    const float fine = n.gfbm2(u, v, 4, 160, 2);
    const float patina = sstep(0.0f, 0.5f, n.gfbm(u + 0.2f, v, 3, 5));
    const float h = 0.3f + 0.55f * dent * dent + 0.03f * ridge + 0.01f * fine;
    const Col tarnish{0.82f, 0.86f, 0.74f};
    const Col c = mixc(Col{1, 1, 1}, tarnish, patina * (1.0f - 0.6f * ridge)) * (0.96f + 0.08f * ridge + 0.03f * fine);
    return outMod(c, 0.06f * (rnd(id, 2) - 0.5f) - 0.06f * ridge + 0.14f * patina, h, 1.0f);
}

/**
 * Riveted plating (automaton chassis): staggered panels 2 x 4 per tile with recessed seams, domed rivets
 * along the panel edges, slightly tilted panel faces, grime in the seams.
 */
MaterialSample rivetPlate(float u, float v, const TexNoise& n) {
    const int rows = 4, cols = 2;  // even row count: the staggering must repeat with the tile
    const float y = v * float(rows);
    const int r = int(std::floor(y));
    const float x = u * float(cols) + ((r & 1) ? 0.5f : 0.0f);
    const int c = int(std::floor(x));
    const float px = x - float(c), py = y - float(r);  // position in the panel, 0..1
    const float ex = std::min(px, 1 - px) / float(cols), ey = std::min(py, 1 - py) / float(rows);  // to the edge, tile units
    const float e = std::min(ex, ey);
    const uint32_t pid = hash2(n.seed, ((c % cols) + cols) % cols, r % rows);
    const float seam = sstep(0.006f, 0.0025f, e);
    const float bevel = sstep(0.0f, 0.012f, e);
    const float tilt = (rnd(pid, 1) - 0.5f) * 0.04f * (px - 0.5f) + (rnd(pid, 2) - 0.5f) * 0.04f * (py - 0.5f);
    // rivets along the horizontal panel edges every 1/12 tile, inset from the edge
    float rivet = 0;
    const float rp = 1.0f / 12.0f;
    const float ru = std::fmod(u + 10.0f, rp) / rp - 0.5f;  // -0.5..0.5 between rivets
    for (float edgeV : {float(r) / float(rows), float(r + 1) / float(rows)}) {
        const float dv = (v - edgeV + (edgeV > v ? 0.016f : -0.016f)) / rp;
        const float d = std::sqrt(ru * ru + dv * dv) / 0.11f;
        if (d < 1) rivet = std::max(rivet, std::sqrt(1 - d * d));
    }
    const float dent = n.gfbm(u, v, 6, 3);
    float scratch = 0;
    scatter(u, v, 5, 5, 3, 1, 0x61u, n, [&](float dx, float dy, uint32_t h) {
        float lx, ly;
        rotate(dx, dy, rnd(h, 3) * TAU, lx, ly);
        scratch = std::max(scratch, capsule(lx, ly, 0.2f + 0.5f * rnd(h, 5), 0.01f, 0.004f) * rnd(h, 6));
    });
    const float pillow = std::sin(3.14159265f * px) * std::sin(3.14159265f * py);  // panels bulge a little
    const float h = 0.5f + 0.08f * bevel + 0.05f * pillow + tilt + 0.01f * dent - 0.35f * seam + 0.28f * rivet - 0.04f * scratch;
    const float grime = sat(seam + 0.6f * sstep(0.02f, 0.004f, e) * sstep(0.0f, 0.6f, n.gfbm(u, v, 10, 3) + 0.3f));
    const float m = (0.95f + 0.1f * (rnd(pid, 3) - 0.5f)) * (1.0f - 0.55f * grime) * (1.0f + 0.1f * scratch) * (1.0f + 0.06f * rivet);
    return outMod(Col{m, m, m}, 0.18f * grime - 0.06f * rivet + 0.05f * scratch, h, 1.0f - 0.5f * seam);
}

/** Moulded rubber: fine stipple and soft lumps. */
MaterialSample rubber(float u, float v, const TexNoise& n) {
    const float stipple = n.gfbm(u, v, 96, 2);
    const float lump = n.gfbm(u + 0.5f, v, 8, 3);
    const float h = 0.5f + 0.1f * stipple + 0.08f * lump;
    const float m = 1.0f + 0.05f * stipple + 0.06f * lump;
    return outMod(Col{m, m, m}, 0.05f * stipple, h, 1.0f);
}

/**
 * Skin micro-relief in body UVs: the polygonal network of fine furrows plus pores at roughly half a
 * millimetre spacing (exaggerated a little: real pores are below a pixel at play distances, this
 * mostly breaks up the specular highlight).
 */
MaterialSample skinPores(float u, float v, const TexNoise& n) {
    const float wx = 0.01f * n.gfbm(u, v, 8, 3), wy = 0.01f * n.gfbm(u + 0.3f, v + 0.8f, 8, 3);
    float f1, f2;
    uint32_t id;
    n.voronoi(u + wx, v + wy, 36, f1, f2, id);
    const float furrow = sstep(0.09f, 0.0f, f2 - f1) * (0.5f + 0.5f * sstep(-0.3f, 0.3f, n.gfbm(u, v, 6, 3)));
    float pore = 0;
    scatter(u, v, 56, 56, 1, 1, 0x71u, n, [&](float dx, float dy, uint32_t h) {
        if (rnd(h, 9) > 0.75f) return;
        const float r = 0.1f + 0.08f * rnd(h, 4);
        const float d2 = (dx * dx + dy * dy) / (r * r);
        if (d2 < 1) pore = std::max(pore, (1 - d2) * (0.5f + 0.5f * rnd(h, 5)));
    });
    // millimetre-scale unevenness: what keeps skin from looking like plastic once pores are below a pixel
    const float undulate = n.gfbm(u, v, 5, 3);
    const float bumps = n.gfbm(u + 0.4f, v + 0.1f, 12, 3);
    const float h = 0.6f + 0.08f * undulate + 0.25f * bumps - 0.22f * furrow - 0.4f * pore;
    const float m = 1.0f - 0.06f * furrow - 0.1f * pore;
    return outMod(Col{m, m * 0.98f, m * 0.98f}, 0.08f * furrow + 0.1f * pore, h, 1.0f - 0.25f * pore);
}

MaterialSample hairStrands(float u, float v, const TexNoise& n) {
    constexpr int HAIR_CLUMPS = 6;
    const float wander = 0.3f * n.gfbm2(u, v, HAIR_CLUMPS, 2, 2);
    const float x = u * float(HAIR_CLUMPS) + wander;
    const int clump = int(std::floor(x));
    const float across = x - float(clump);
    const uint32_t id = hash2(n.seed, ((clump % HAIR_CLUMPS) + HAIR_CLUMPS) % HAIR_CLUMPS, 7);
    const float crown = std::pow(std::sin(3.14159265f * across), 0.6f);
    const float fine = n.gfbm2(u, v, 96, 3, 3);
    const float strand = n.gfbm2(u + 0.37f, v, 40, 2, 2);
    const float lift = 0.1f * (rnd(id, 1) - 0.5f);
    float stray = 0;
    constexpr int STRAY_CELLS_ACROSS = 8, STRAY_CELLS_ALONG = 2;
    scatter(u, v, STRAY_CELLS_ACROSS, STRAY_CELLS_ALONG, 1, 1, 0x91u, n, [&](float dx, float dy, uint32_t h) {
        if (rnd(h, 2) > 0.5f) return;
        float lx, ly;
        const float alongV = 1.5707963f + (rnd(h, 3) - 0.5f) * 0.25f;
        rotate(dx / float(STRAY_CELLS_ACROSS), dy / float(STRAY_CELLS_ALONG), alongV, lx, ly);
        stray = std::max(stray, capsule(lx, ly, 0.12f + 0.2f * rnd(h, 4), 0.004f, 0.0015f));
    });
    const float h = 0.3f + 0.4f * crown + lift + 0.1f * fine + 0.06f * strand + 0.08f * stray;
    const float m = (0.8f + 0.22f * crown) * (1.0f + 0.14f * fine + 0.08f * strand) * (0.9f + 0.18f * rnd(id, 2)) + 0.06f * stray;
    const float rough = -0.1f * crown + 0.05f * fine + 0.08f * (1.0f - crown);
    return outMod(Col{m, m * 0.98f, m * 0.95f}, rough, h, 1.0f - 0.3f * (1.0f - crown) * (1.0f - crown));
}

MaterialSample filigreePlate(float u, float v, const TexNoise& n) {
    const float uw = u - std::floor(u), vw = v - std::floor(v);
    const float fine = n.gfbm2(u, v, 4, 220, 2);
    const float p0 = std::abs(std::sin(3.14159265f * (u * 2.0f + 0.22f * std::sin(TAU * v * 2.0f))));
    const float p1 = std::abs(std::sin(3.14159265f * (v * 2.0f - 0.22f * std::sin(TAU * u * 2.0f))));
    const float vine = sstep(0.16f, 0.04f, std::min(p0, p1));
    const float u2 = u * 2.0f - std::floor(u * 2.0f);
    const float v2 = v * 2.0f - std::floor(v * 2.0f);
    const float ring = sstep(0.08f, 0.02f, std::abs(std::hypot(u2 - 0.5f, v2 - 0.5f) - 0.26f));
    const float scroll = std::max(vine, ring * 0.85f);
    const float patina = sstep(-0.15f, 0.55f, n.gfbm(u + 0.15f, v + 0.35f, 5, 3));
    const float border = sstep(0.035f, 0.008f, std::min(std::min(uw, 1.0f - uw), std::min(vw, 1.0f - vw)));
    const float ridge = std::max(scroll, border);
    const float h = 0.42f + 0.42f * ridge + 0.03f * fine;
    const float groove = (1.0f - ridge) * (0.45f + 0.55f * patina);
    const float m = (0.86f + 0.28f * ridge) * (1.0f - 0.28f * groove) + 0.04f * fine;
    return outMod(Col{m, m * (0.99f + 0.02f * ridge), m * (0.96f + 0.01f * ridge)}, 0.16f * groove - 0.12f * ridge + 0.04f * fine, h, 1.0f - 0.45f * groove);
}

MaterialSample brocadeCloth(float u, float v, const TexNoise& n) {
    const float twill = n.gfbm2(u, v, 56, 56, 2);
    const float dx = std::abs((u * 6.0f - std::floor(u * 6.0f)) - 0.5f);
    const float dy = std::abs((v * 6.0f - std::floor(v * 6.0f)) - 0.5f);
    const float diamond = sstep(0.36f, 0.18f, dx + dy);
    const float fleur = sstep(0.14f, 0.04f, std::hypot(dx, dy));
    const float motif = std::max(diamond * 0.65f, fleur);
    const float fold = n.gfbm(u, v, 4, 3);
    const float h = 0.45f + 0.22f * motif + 0.07f * twill + 0.08f * fold;
    const float m = (0.92f + 0.20f * motif + 0.05f * twill) * (0.96f + 0.08f * fold);
    return outMod(Col{m, m * 0.99f, m * 0.98f}, 0.06f * twill - 0.10f * motif, h, 1.0f - 0.18f * (1.0f - motif));
}

MaterialSample quiltedLeather(float u, float v, const TexNoise& n) {
    const float grain = n.gfbm(u, v, 28, 3);
    const float a = (u + v) * 5.0f, b = (u - v) * 5.0f;
    const float s1 = std::abs((a - std::floor(a)) - 0.5f);
    const float s2 = std::abs((b - std::floor(b)) - 0.5f);
    const float seam = sstep(0.06f, 0.015f, std::min(s1, s2));
    const float pillow = sstep(0.0f, 0.26f, std::min(s1, s2));
    const float h = 0.46f + 0.30f * pillow + 0.08f * grain - 0.34f * seam;
    const float m = (0.94f + 0.12f * pillow + 0.05f * grain) * (1.0f - 0.38f * seam);
    return outMod(Col{m, m * 0.98f, m * 0.95f}, 0.18f * seam - 0.06f * pillow + 0.05f * grain, h, 1.0f - 0.48f * seam);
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

std::vector<MaterialSpec> characterMaterialSpecs(uint32_t seed) {
    std::vector<MaterialSpec> s(CHARACTER_LAYERS);
    s[CM_PORES] = spec("pores", skinPores, seed + 21, 4.0f, 0.0f);
    s[CM_CANVAS] = spec("canvas", canvasWeave, seed + 22, 3.0f, 0.4f);
    s[CM_TWILL] = spec("twill", twillWeave, seed + 23, 3.0f, 0.4f);
    s[CM_LEATHER] = spec("leather", leather, seed + 24, 2.5f, 0.3f);
    s[CM_BRUSHED] = spec("brushed", brushedMetal, seed + 25, 2.0f, 0.0f, false, true);
    s[CM_HAMMERED] = spec("hammered", hammeredBrass, seed + 26, 2.5f, 0.0f);
    s[CM_PLATE] = spec("plate", rivetPlate, seed + 27, 3.0f, 0.5f, false, true);
    s[CM_RUBBER] = spec("rubber", rubber, seed + 28, 1.5f, 0.0f);
    s[CM_HAIR] = spec("hair", hairStrands, seed + 29, 2.0f, 0.5f, false, true);
    s[CM_FILIGREE] = spec("filigree", filigreePlate, seed + 30, 3.4f, 0.55f, false, true);
    s[CM_BROCADE] = spec("brocade", brocadeCloth, seed + 31, 2.8f, 0.45f, false, true);
    s[CM_QUILTED] = spec("quilted", quiltedLeather, seed + 32, 3.2f, 0.5f, false, true);
    for (MaterialSpec& m : s) m.modulation = true;
    return s;
}

std::vector<MaterialPixels> buildCharacterMaterials(JobSystem& jobs, int size, uint32_t seed) {
    return build(jobs, size, characterMaterialSpecs(seed));
}

std::vector<MaterialPixels> buildTerrainMaterials(JobSystem& jobs, int size, uint32_t seed) {
    return build(jobs, size, terrainMaterialSpecs(seed));
}
std::vector<MaterialPixels> buildVegetationMaterials(JobSystem& jobs, int size, uint32_t seed) {
    return build(jobs, size, vegetationMaterialSpecs(seed));
}

}  // namespace game
