// Steam city materials: soot-stained brick, cobbles, riveted iron, brass with verdigris, slate,
// soot glass, weathered planks, dressed stone. Each layer tiles over a fixed world size (see
// CITY_TILE_METRES in shaders_city.hpp): brick 2 m, cobble 1.5 m, iron 2 m, brass 1 m, slate 2 m,
// glass 1 m, planks 2 m, stone 2 m.
#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/materials.hpp"

namespace game {
using namespace mm;

namespace {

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
float rnd(uint32_t h, int salt) { return float(hash2(h, salt, 0x5bd1) >> 8) * (1.0f / 16777216.0f); }
MaterialSample res(Col a, float rough, float h, float ao) { return {a.r, a.g, a.b, sat(rough), sat(h), sat(ao)}; }

/** Running-bond grid: cell id, local coordinates in [0,1] and distance to the joint (cell units). */
struct Cell {
    uint32_t id;
    float lx, ly, edge;  // edge: min distance to the cell border in units of the shorter side
    float ex, ey;        // distances to the nearest vertical / horizontal border (same units)
    /** Edge distance with corners rounded by r. */
    float rounded(float r) const {
        if (ex >= r || ey >= r) return std::min(ex, ey);
        return r - std::hypot(r - ex, r - ey);
    }
};
Cell bond(float u, float v, int cols, int rows, uint32_t seed, float offset = 0.5f) {
    const float y = v * float(rows);
    const int row = int(std::floor(y));
    const float x = u * float(cols) + ((row & 1) ? offset : 0.0f);
    const int col = int(std::floor(x));
    Cell c;
    c.id = hash2(seed, ((col % cols) + cols) % cols, ((row % rows) + rows) % rows);
    c.lx = x - float(col), c.ly = y - float(row);
    const float aspect = (1.0f / float(cols)) / (1.0f / float(rows));  // cell width / height
    c.ex = std::min(c.lx, 1 - c.lx) * aspect;
    c.ey = std::min(c.ly, 1 - c.ly);
    c.edge = std::min(c.ex, c.ey);
    return c;
}

// --------------------------------------------------------------------------- brick (2 m)
MaterialSample brick(float u, float v, const TexNoise& n) {
    const float wu = n.gfbm(u, v, 24, 2) * 0.0015f;
    const Cell c = bond(u + wu, v, 8, 24, n.seed ^ 0xb1u);
    const float mortar = 0.075f;  // ~6 mm of an 83 mm course
    const float chip = n.value(u * 160, v * 480, 160);
    const float edgeR = c.edge - mortar - 0.05f * sstep(0.65f, 0.95f, chip);
    const float inBrick = sstep(0.0f, 0.06f, edgeR);
    const float t = rnd(c.id, 1);
    Col tone = mixc(Col{0.29f, 0.085f, 0.05f}, Col{0.36f, 0.15f, 0.08f}, t);
    if (rnd(c.id, 2) < 0.12f) tone = Col{0.16f, 0.06f, 0.04f};      // over-fired clinker
    if (rnd(c.id, 3) < 0.06f) tone = Col{0.42f, 0.27f, 0.15f};      // pale sand brick
    const float grain = n.gfbm(u, v, 96, 3);
    tone = tone * (0.85f + 0.25f * grain);
    const Col mortarC = Col{0.2f, 0.19f, 0.17f} * (0.8f + 0.3f * n.value(u * 300, v * 300, 300));
    Col a = mixc(mortarC, tone, inBrick);
    // soot: blotchy dark film, heavier in the mortar
    const float soot = sstep(-0.1f, 0.5f, n.gfbm(u, v, 3, 4));
    a = a * mixf(1.0f, 0.55f, soot * (0.5f + 0.5f * (1 - inBrick)));
    const float h = inBrick * (0.6f + 0.15f * grain + 0.1f * (rnd(c.id, 4) - 0.5f)) + (1 - inBrick) * 0.2f;
    return res(a, mixf(0.95f, 0.82f + 0.1f * grain, inBrick), h, mixf(0.55f, 1.0f, inBrick));
}

// --------------------------------------------------------------------------- cobble setts (1.5 m)
MaterialSample cobble(float u, float v, const TexNoise& n) {
    const float wu = n.gfbm(u, v, 6, 2) * 0.004f, wv = n.gfbm(u + 0.3f, v, 6, 2) * 0.004f;
    const Cell c = bond(u + wu, v + wv, 12, 14, n.seed ^ 0xc0u, 0.37f + 0.0f);
    const float jitter = 0.05f * (rnd(c.id, 5) - 0.5f) + 0.03f * n.gfbm(u, v, 40, 2);
    const float e = c.rounded(0.3f) - 0.045f + jitter;
    const float dome = sat(e * 4.0f);
    const float stone = sstep(0.0f, 0.05f, e);
    const float grain = n.gfbm(u, v, 64, 3);
    Col tone = mixc(Col{0.12f, 0.115f, 0.11f}, Col{0.2f, 0.185f, 0.165f}, rnd(c.id, 1));
    if (rnd(c.id, 2) < 0.2f) tone = Col{0.17f, 0.12f, 0.09f};  // rusty granite
    tone = tone * (0.85f + 0.3f * grain);
    // polished tops (cart wheels), grime in the joints
    const Col joint = Col{0.04f, 0.035f, 0.03f};
    Col a = mixc(joint, tone, stone);
    const float wear = dome * sstep(0.3f, 0.8f, rnd(c.id, 3) + 0.3f * grain);
    a = a * mixf(1.0f, 1.12f, wear);
    const float h = stone * (0.45f + 0.4f * std::sqrt(dome) + 0.05f * grain);
    return res(a, mixf(0.95f, mixf(0.7f, 0.45f, wear), stone), h, mixf(0.35f, 1.0f, stone));
}

// --------------------------------------------------------------------------- riveted iron (2 m)
MaterialSample iron(float u, float v, const TexNoise& n) {
    const Cell c = bond(u, v, 2, 4, n.seed ^ 0x1eu, 0.5f);  // 1 m x 0.5 m plates
    const float seam = sstep(0.0f, 0.02f, c.edge - 0.012f);
    // rivets every ~6 cm along the plate border
    const float px = c.lx * 1.0f, py = c.ly * 0.5f;  // metres inside the plate
    float rivet = 0;
    const float inset = 0.035f;
    auto row = [&](float d, float along, float len) {
        if (std::abs(d - inset) > 0.02f) return;
        const float k = std::round(along / 0.06f) * 0.06f;
        if (k < inset || k > len - inset) return;
        const float rr = std::sqrt((d - inset) * (d - inset) + (along - k) * (along - k)) / 0.014f;
        if (rr < 1) rivet = std::max(rivet, std::sqrt(1 - rr * rr));
    };
    row(px, py, 0.5f), row(1.0f - px, py, 0.5f), row(py, px, 1.0f), row(0.5f - py, px, 1.0f);
    const float grain = n.gfbm(u, v, 48, 4);
    Col a = mixc(Col{0.05f, 0.052f, 0.055f}, Col{0.09f, 0.085f, 0.08f}, sat(0.5f + grain + 0.4f * (rnd(c.id, 1) - 0.5f)));
    // rust: streaks running down from seams and rivets
    const float streak = sstep(0.2f, 0.7f, n.gfbm2(u, v, 24, 3, 3)) * sstep(0.2f, 0.0f, std::min(c.ly, 1 - c.ly) - 0.0f + 0.0f);
    const float rust = sat(sstep(0.15f, 0.55f, n.gfbm(u + 0.4f, v, 5, 5)) * 0.7f + streak * 0.5f);
    a = mixc(a, Col{0.17f, 0.065f, 0.025f} * (0.8f + 0.4f * grain), rust);
    a = mixc(Col{0.015f, 0.012f, 0.01f}, a, seam);
    a = mixc(a, Col{0.11f, 0.1f, 0.095f}, rivet * 0.6f);
    const float h = 0.5f + 0.02f * grain + 0.25f * rivet - 0.25f * (1 - seam) - 0.02f * rust;
    return res(a, mixf(0.55f, 0.9f, rust), h, mixf(0.5f, 1.0f, seam));
}

// --------------------------------------------------------------------------- brass / copper with verdigris (1 m)
MaterialSample brass(float u, float v, const TexNoise& n) {
    const float brush = n.gfbm2(u, v, 2, 160, 2);
    const float pat = n.gfbm(u, v, 4, 5);
    const float cav = n.gfbm(u + 0.5f, v, 12, 3);
    const float verd = sstep(0.0f, 0.35f, pat + 0.25f * cav);
    Col metal = mixc(Col{0.55f, 0.36f, 0.12f}, Col{0.42f, 0.22f, 0.1f}, sat(0.5f + pat));  // brass to copper
    metal = metal * (0.9f + 0.15f * brush);
    const Col green = mixc(Col{0.1f, 0.3f, 0.24f}, Col{0.2f, 0.38f, 0.3f}, sat(0.5f + cav));
    Col a = mixc(metal, green, verd * 0.9f);
    a = a * mixf(1.0f, 0.6f, sstep(0.3f, 0.7f, n.gfbm(u, v + 0.2f, 2, 3)) * 0.6f);  // tarnish
    // roughness < 0.5 marks bare metal for the shader (metalness from roughness + hue)
    return res(a, mixf(0.3f + 0.1f * brush, 0.85f, verd), 0.5f + 0.06f * verd * cav + 0.01f * brush, 1.0f - 0.2f * verd);
}

// --------------------------------------------------------------------------- slate tiles (2 m)
MaterialSample slate(float u, float v, const TexNoise& n) {
    const Cell c = bond(u, v, 8, 10, n.seed ^ 0x51u, 0.5f);  // 25 cm wide, 20 cm exposed
    const float grain = n.gfbm2(u, v, 32, 8, 3);
    const float split = sstep(0.0f, 0.03f, c.edge - 0.02f);
    // each tile thickens towards its lower edge (it overlaps the row below)
    const float lift = (1 - c.ly) * 0.35f;
    Col tone = mixc(Col{0.06f, 0.065f, 0.075f}, Col{0.1f, 0.1f, 0.11f}, rnd(c.id, 1));
    tone = tone * (0.85f + 0.3f * grain);
    const float lichen = sstep(0.25f, 0.5f, n.gfbm(u, v, 4, 4)) * 0.4f;
    Col a = mixc(tone, Col{0.15f, 0.15f, 0.1f}, lichen);
    a = mixc(Col{0.02f, 0.02f, 0.02f}, a, split);
    return res(a, 0.62f + 0.2f * grain, 0.3f + lift * split + 0.03f * grain, mixf(0.4f, 1.0f, split * (0.5f + c.ly * 0.5f)));
}

// --------------------------------------------------------------------------- soot glass (1 m)
MaterialSample glass(float u, float v, const TexNoise& n) {
    const float grime = sstep(-0.2f, 0.6f, n.gfbm(u, v, 3, 5));
    const float drips = sstep(0.3f, 0.7f, n.gfbm2(u, v, 18, 2, 3));
    const float bubble = n.gfbm(u, v, 30, 2);
    Col a = Col{0.03f, 0.035f, 0.035f} * (0.9f + 0.2f * bubble);
    a = mixc(a, Col{0.07f, 0.06f, 0.045f}, sat(grime * 0.6f + drips * 0.3f));
    return res(a, mixf(0.08f, 0.55f, sat(grime * 0.7f + drips * 0.3f)), 0.5f + 0.01f * bubble, 1.0f);
}

// --------------------------------------------------------------------------- planks (2 m, boards along v)
MaterialSample planks(float u, float v, const TexNoise& n) {
    const int boards = 13;
    const float x = u * float(boards);
    const int b = int(std::floor(x));
    const float lx = x - float(b);
    const uint32_t id = hash2(n.seed, ((b % boards) + boards) % boards, 0);
    // boards are cut to different lengths: a butt joint somewhere along v
    const float cut = rnd(id, 2);
    const float vv = v + rnd(id, 3);
    float dcut = std::fmod(v - cut + 1.5f, 1.0f) - 0.5f;  // signed distance to the butt joint along v
    const float side = sstep(0.0f, 0.06f, std::min(lx, 1 - lx));
    const float g2 = std::min(side, sstep(0.0f, 0.003f, std::abs(dcut)));
    const float grain = n.gfbm2(u * 0.2f + rnd(id, 4), vv, 3, 40, 4);
    const float knots = sstep(0.75f, 0.9f, n.value(u * 40, vv * 8, 40));
    Col tone = mixc(Col{0.17f, 0.12f, 0.08f}, Col{0.24f, 0.19f, 0.13f}, rnd(id, 1));
    tone = tone * (0.75f + 0.35f * (0.5f + 0.5f * grain));
    tone = mixc(tone, Col{0.06f, 0.04f, 0.03f}, knots * 0.6f);
    const float weather = sstep(0.0f, 0.6f, n.gfbm(u, v, 3, 4));
    tone = mixc(tone, Col{0.2f, 0.19f, 0.17f}, weather * 0.5f);  // silvered grey
    Col a = mixc(Col{0.02f, 0.015f, 0.01f}, tone, g2);
    // nail heads next to the butt joint
    float nail = 0;
    for (float nx : {0.3f, 0.7f})
        for (float ny : {-0.012f, 0.012f}) {
            const float d = std::hypot((lx - nx) * (2.0f / float(boards)), dcut - ny) / 0.004f;
            nail = std::max(nail, sstep(1.0f, 0.6f, d));
        }
    a = mixc(a, Col{0.05f, 0.05f, 0.05f}, nail);
    return res(a, 0.8f + 0.1f * grain, g2 * (0.55f + 0.06f * grain) + 0.05f * nail, mixf(0.5f, 1.0f, g2));
}

// --------------------------------------------------------------------------- dressed stone (2 m)
MaterialSample stone(float u, float v, const TexNoise& n) {
    const Cell c = bond(u, v, 4, 4, n.seed ^ 0x57u, 0.5f);  // 50 cm flags / ashlar
    const float joint = sstep(0.0f, 0.02f, c.edge - 0.012f);
    const float grain = n.gfbm(u, v, 40, 4);
    const float speck = n.value(u * 500, v * 500, 500);
    Col tone = mixc(Col{0.28f, 0.27f, 0.25f}, Col{0.36f, 0.33f, 0.28f}, rnd(c.id, 1));
    tone = tone * (0.85f + 0.2f * grain + 0.08f * (speck - 0.5f));
    const float stain = sstep(0.1f, 0.6f, n.gfbm(u, v, 3, 5));
    tone = mixc(tone, Col{0.12f, 0.115f, 0.11f}, stain * 0.55f);
    const float crack = sstep(0.02f, 0.0f, std::abs(n.gfbm(u + 0.2f, v, 6, 4))) * (rnd(c.id, 2) < 0.3f ? 1.0f : 0.0f);
    Col a = mixc(Col{0.06f, 0.06f, 0.055f}, tone, joint * (1 - crack * 0.7f));
    return res(a, mixf(0.95f, 0.75f + 0.1f * grain, joint), joint * (0.55f + 0.04f * grain + 0.03f * (rnd(c.id, 3) - 0.5f)) - crack * 0.05f,
               mixf(0.45f, 1.0f, joint));
}

MaterialSpec spec(const char* name, MaterialRecipe r, uint32_t seed, float normalStrength, float ao) {
    MaterialSpec s;
    s.name = name;
    s.recipe = std::move(r);
    s.seed = seed;
    s.normalStrength = normalStrength;
    s.aoStrength = ao;
    return s;
}

}  // namespace

std::vector<MaterialSpec> cityMaterialSpecs(uint32_t seed) {
    std::vector<MaterialSpec> s(CITY_LAYERS);
    s[C_BRICK] = spec("brick", brick, seed + 21, 6.0f, 0.8f);
    s[C_COBBLE] = spec("cobble", cobble, seed + 22, 8.0f, 0.9f);
    s[C_IRON] = spec("iron", iron, seed + 23, 5.0f, 0.5f);
    s[C_BRASS] = spec("brass", brass, seed + 24, 2.0f, 0.3f);
    s[C_SLATE] = spec("slate", slate, seed + 25, 6.0f, 0.7f);
    s[C_GLASS] = spec("glass", glass, seed + 26, 1.0f, 0.0f);
    s[C_PLANKS] = spec("planks", planks, seed + 27, 5.0f, 0.6f);
    s[C_STONE] = spec("stone", stone, seed + 28, 5.0f, 0.7f);
    return s;
}

std::vector<MaterialPixels> buildCityMaterials(JobSystem& jobs, int size, uint32_t seed) {
    std::vector<MaterialPixels> res;
    for (MaterialSpec s : cityMaterialSpecs(seed)) {
        s.supersample = false;
        res.push_back(toPixels(synthesizeField(jobs, size, s)));
    }
    return res;
}

}  // namespace game
