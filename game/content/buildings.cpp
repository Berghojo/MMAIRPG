#include "game/content/buildings.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/buildings_interior.hpp"
#include "game/content/kit_mesh.hpp"
#include "game/content/materials.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float PI = 3.14159265f;
constexpr float BAY_W = 3.4f;            // nominal tenement bay (scaled to the facade's bay width)
constexpr float FACTORY_BAY_W = 6.0f;    // nominal factory bay
constexpr float FACTORY_H = 11.0f;       // nominal factory wall height (scaled to the hall)
constexpr float BODY_INSET = 0.3f;       // building body behind the facade panels
constexpr float MANSARD_IN = 1.6f, MANSARD_UP = 4.2f;
constexpr float MIN_PLINTH_SEGMENT = 0.05f;

using detail::M;

float rnd01(uint32_t h) { return float(h >> 8) * (1.0f / 16777216.0f); }

// ------------------------------------------------------------------ facade panels

struct Opening {
    float x0, x1;
};

/**
 * Facade panel W x H, front at z = 0 (outwards +z), with openings [x0,x1] x [y0, y1 + arch] cut
 * through to z = -depth. Glass (or nothing when `glass` is false) at the back of the reveal.
 */
void panel(M& m, int wallLayer, float W, float H, const std::vector<Opening>& ops, float y0, float y1, float arch, float depth,
           bool glass, Vec3 wallTint = {1, 1, 1}) {
    constexpr int ARCH_SEGS = 8;
    auto top = [&](const Opening& o, float x) {
        if (arch <= 0) return y1;
        const float hw = (o.x1 - o.x0) / 2, t = (x - (o.x0 + hw)) / hw;
        return y1 + arch * std::sqrt(std::max(0.0f, 1 - t * t));
    };
    m.mat(wallLayer, 0, wallTint);
    const Vec3 F{0, 0, 1};
    float prev = 0;
    for (const Opening& o : ops) {
        if (o.x0 > prev) m.quad({prev, 0, 0}, {o.x0, 0, 0}, {o.x0, H, 0}, {prev, H, 0}, F);
        if (y0 > 0) m.quad({o.x0, 0, 0}, {o.x1, 0, 0}, {o.x1, y0, 0}, {o.x0, y0, 0}, F);
        const int segs = arch > 0 ? ARCH_SEGS : 1;
        for (int i = 0; i < segs; ++i) {
            const float xa = o.x0 + (o.x1 - o.x0) * float(i) / float(segs), xb = o.x0 + (o.x1 - o.x0) * float(i + 1) / float(segs);
            const float ya = top(o, xa), yb = top(o, xb);
            if (H > std::max(ya, yb)) m.quad({xa, ya, 0}, {xb, yb, 0}, {xb, H, 0}, {xa, H, 0}, F);
            // arch / lintel reveal (faces down into the opening)
            m.ao = 0.75f;
            m.quadAuto({xa, ya, 0}, {xb, yb, 0}, {xb, yb, -depth}, {xa, ya, -depth}, {0, -1, 0});
            m.ao = 1;
        }
        m.ao = 0.8f;
        m.quad({o.x0, y0, 0}, {o.x0, y0, -depth}, {o.x0, y1, -depth}, {o.x0, y1, 0}, {1, 0, 0});
        m.quad({o.x1, y0, -depth}, {o.x1, y0, 0}, {o.x1, y1, 0}, {o.x1, y1, -depth}, {-1, 0, 0});
        if (y0 > 0) m.quad({o.x0, y0, 0}, {o.x1, y0, 0}, {o.x1, y0, -depth}, {o.x0, y0, -depth}, {0, 1, 0});
        m.ao = 1;
        if (glass) {
            m.mat(C_GLASS, CF_GLASS);
            for (int i = 0; i < segs; ++i) {
                const float xa = o.x0 + (o.x1 - o.x0) * float(i) / float(segs), xb = o.x0 + (o.x1 - o.x0) * float(i + 1) / float(segs);
                m.quadAuto({xa, y0, -depth}, {xb, y0, -depth}, {xb, top(o, xb), -depth}, {xa, top(o, xa), -depth}, F);
            }
            m.mat(wallLayer, 0, wallTint);
        }
        prev = o.x1;
    }
    if (W > prev) m.quad({prev, 0, 0}, {W, 0, 0}, {W, H, 0}, {prev, H, 0}, F);
}

/** Window joinery: a mullion and a transom (dark painted iron/wood) just in front of the glass. */
void joinery(M& m, const Opening& o, float y0, float y1, float depth, int mullions, float transomAt) {
    m.mat(C_PLANKS, CF_TINT, {0.55f, 0.55f, 0.55f});
    const float z = -depth + 0.02f;
    for (int i = 1; i <= mullions; ++i) {
        const float x = o.x0 + (o.x1 - o.x0) * float(i) / float(mullions + 1);
        m.box({x - 0.035f, y0, z}, {x + 0.035f, y1, z + 0.06f}, 4 | 8 | 16);
    }
    if (transomAt > 0) m.box({o.x0, transomAt - 0.035f, z}, {o.x1, transomAt + 0.035f, z + 0.06f}, 1 | 2 | 16);
    // frame
    m.box({o.x0, y0, z}, {o.x0 + 0.06f, y1, z + 0.07f}, 16);
    m.box({o.x1 - 0.06f, y0, z}, {o.x1, y1, z + 0.07f}, 16);
}

void sill(M& m, const Opening& o, float y) {
    m.mat(C_STONE, 0, {0.9f, 0.86f, 0.78f});
    m.box({o.x0 - 0.12f, y - 0.12f, -0.02f}, {o.x1 + 0.12f, y, 0.15f});
    m.box({o.x0 - 0.08f, y - 0.26f, 0.0f}, {o.x0 + 0.08f, y - 0.12f, 0.11f});
    m.box({o.x1 - 0.08f, y - 0.26f, 0.0f}, {o.x1 + 0.08f, y - 0.12f, 0.11f});
}
void lintel(M& m, const Opening& o, float y, bool keystone) {
    m.mat(C_STONE, 0, {0.9f, 0.86f, 0.78f});
    if (keystone) {
        const float c = (o.x0 + o.x1) / 2;
        m.box({c - 0.16f, y - 0.25f, -0.01f}, {c + 0.16f, y + 0.12f, 0.10f});
        m.mat(C_BRASS);
        m.box({c - 0.18f, y + 0.12f, 0.0f}, {c + 0.18f, y + 0.18f, 0.12f});
    } else {
        m.box({o.x0 - 0.14f, y, -0.01f}, {o.x1 + 0.14f, y + 0.3f, 0.10f});
        m.mat(C_BRASS);
        m.box({o.x0 - 0.16f, y + 0.3f, 0.0f}, {o.x1 + 0.16f, y + 0.36f, 0.12f});
    }
}
void bayTrim(M& m, float H, bool ground = false) {
    m.mat(C_STONE, 0, {0.92f, 0.88f, 0.80f});
    m.box({0.0f, 0.0f, 0.0f}, {0.14f, H - 0.16f, 0.10f});
    m.box({BAY_W - 0.14f, 0.0f, 0.0f}, {BAY_W, H - 0.16f, 0.10f});
    m.box({0.0f, 0.0f, 0.0f}, {0.18f, 0.26f, 0.14f});
    m.box({BAY_W - 0.18f, 0.0f, 0.0f}, {BAY_W, 0.26f, 0.14f});
    m.box({0.0f, H - 0.34f, 0.0f}, {0.18f, H - 0.16f, 0.15f});
    m.box({BAY_W - 0.18f, H - 0.34f, 0.0f}, {BAY_W, H - 0.16f, 0.15f});
    m.box({0.0f, H - 0.16f, 0.0f}, {BAY_W, H, 0.11f});
    if (!ground) {
        m.mat(C_BRASS);
        m.box({0.28f, H - 0.24f, 0.0f}, {0.40f, H - 0.16f, 0.13f});
        m.box({BAY_W - 0.40f, H - 0.24f, 0.0f}, {BAY_W - 0.28f, H - 0.16f, 0.13f});
    }
}

/** Distant facade: one quad, the shader draws the window from the rect in the colour bytes. */
MeshData procQuad(int wallLayer, float W, float H, float x0, float y0, float x1, float y1) {
    M m;
    m.mat(wallLayer, CF_PROCWIN);
    const Vec3 n{0, 0, 1};
    const uint32_t a = m.v({0, 0, 0}, n, 0, 0), b = m.v({W, 0, 0}, n, 1, 0), c = m.v({W, H, 0}, n, 1, 1), e = m.v({0, H, 0}, n, 0, 1);
    for (uint32_t i : {a, b, c, e}) {
        MeshVertex& mv = m.d.vertices[i];
        mv.r = uint8_t(std::lround(x0 / W * 255)), mv.g = uint8_t(std::lround(y0 / H * 255));
        mv.b = uint8_t(std::lround(x1 / W * 255)), mv.a = uint8_t(std::lround(std::min(y1 / H, 1.0f) * 255));
    }
    m.d.quad(a, b, c, e);
    return std::move(m.d);
}

KitPiece bayPiece(MeshData lod0, MeshData lod1) {
    KitPiece k;
    k.lod[0] = std::move(lod0);
    k.lod[1] = std::move(lod1);
    k.lodDistance[0] = 95, k.lodDistance[1] = 1e9f;
    k.maxDistance = 1800;
    k.castsShadow = false;
    return k;
}

KitPiece windowBay(int kind) {
    // kind 0 rect, 1 arched, 2 pair
    M m;
    const float H = CityPlan::STOREY, D = 0.22f;
    const float y0 = 0.85f, y1 = kind == 1 ? 2.55f : 2.85f, arch = kind == 1 ? 0.6f : 0.0f;
    std::vector<Opening> ops = kind == 2 ? std::vector<Opening>{{0.5f, 1.5f}, {1.9f, 2.9f}} : std::vector<Opening>{{1.0f, 2.4f}};
    panel(m, C_BRICK, BAY_W, H, ops, y0, y1, arch, D, true);
    for (const Opening& o : ops) {
        joinery(m, o, y0, y1, D, 1, kind == 1 ? y1 : 2.15f);
        sill(m, o, y0);
        lintel(m, o, y1 + arch, kind == 1);
    }
    bayTrim(m, H, false);
    return bayPiece(std::move(m.d), procQuad(C_BRICK, BAY_W, H, ops.front().x0, y0, ops.back().x1, y1 + arch));
}

KitPiece balconyBay() {
    M m;
    const float H = CityPlan::STOREY, D = 0.22f;
    const Opening o{1.0f, 2.4f};
    panel(m, C_BRICK, BAY_W, H, {o}, 0.0f, 2.8f, 0.0f, D, true);
    joinery(m, o, 0.0f, 2.8f, D, 1, 2.2f);
    lintel(m, o, 2.8f, false);
    // slab on two iron consoles
    m.mat(C_STONE, 0, {0.85f, 0.82f, 0.76f});
    m.box({0.45f, -0.16f, 0.0f}, {2.95f, 0.02f, 1.05f});
    m.mat(C_IRON);
    for (float x : {0.7f, 2.7f}) m.box({x - 0.05f, -0.6f, 0.0f}, {x + 0.05f, -0.16f, 0.8f}, 16);
    // railing: rails + balusters (front and sides)
    const float rh = 1.0f;
    m.box({0.5f, rh - 0.05f, 0.95f}, {2.9f, rh, 1.0f});
    m.box({0.5f, 0.12f, 0.95f}, {2.9f, 0.16f, 1.0f}, 1 | 2);
    for (float x : {0.5f, 2.85f}) m.box({x, rh - 0.05f, 0.0f}, {x + 0.05f, rh, 1.0f}, 16 | 32);
    for (float x = 0.55f; x < 2.88f; x += 0.13f) m.box({x, 0.02f, 0.96f}, {x + 0.022f, rh - 0.05f, 0.99f}, 4 | 8);
    for (float z = 0.1f; z < 0.95f; z += 0.13f)
        for (float x : {0.51f, 2.86f}) m.box({x, 0.02f, z}, {x + 0.03f, rh - 0.05f, z + 0.022f}, 4 | 8);
    bayTrim(m, H, false);
    KitPiece k = bayPiece(std::move(m.d), {});
    // LOD1/2 keep the slab (it reads from far away)
    M far;
    far.mat(C_BRICK, CF_PROCWIN);
    far.d = procQuad(C_BRICK, BAY_W, H, o.x0, 0.0f, o.x1, 2.8f);
    far.mat(C_STONE, 0, {0.85f, 0.82f, 0.76f});
    far.box({0.45f, -0.16f, 0.0f}, {2.95f, 0.02f, 1.05f}, 16);
    far.mat(C_IRON);
    far.box({0.5f, 0.02f, 0.95f}, {2.9f, rh, 1.0f}, 4 | 16);
    k.lod[1] = std::move(far.d);
    k.castsShadow = true;
    return k;
}

KitPiece blankBay(float H) {
    M m;
    m.mat(C_BRICK);
    m.quad({0, 0, 0}, {BAY_W, 0, 0}, {BAY_W, H, 0}, {0, H, 0}, {0, 0, 1});
    KitPiece k = bayPiece(m.d, m.d);
    k.lod[0] = std::move(m.d);
    return k;
}

KitPiece groundWindowBay() {
    M m;
    const float H = CityPlan::GROUND_STOREY, D = 0.25f;
    const Opening o{1.0f, 2.4f};
    const float y0 = 1.25f, y1 = 3.35f;
    panel(m, C_BRICK, BAY_W, H, {o}, y0, y1, 0.0f, D, true);
    joinery(m, o, y0, y1, D, 1, 2.7f);
    sill(m, o, y0);
    lintel(m, o, y1, false);
    m.mat(C_IRON);  // security bars
    for (int i = 1; i <= 4; ++i) {
        const float x = o.x0 + (o.x1 - o.x0) * float(i) / 5.0f;
        m.tube({x, y0, 0.05f}, {x, y1, 0.05f}, 0.018f, 0.018f, 4, false);
    }
    m.box({o.x0, y0 + 0.45f, 0.02f}, {o.x1, y0 + 0.5f, 0.08f});
    bayTrim(m, H, true);
    return bayPiece(std::move(m.d), procQuad(C_BRICK, BAY_W, H, o.x0, y0, o.x1, y1));
}

KitPiece shopBay() {
    M m;
    const float H = CityPlan::GROUND_STOREY, D = 0.18f;
    const Opening o{0.35f, 3.05f};
    const float y0 = 0.55f, y1 = 2.95f;
    panel(m, C_BRICK, BAY_W, H, {o}, y0, y1, 0.0f, D, true);
    // painted shop front: stall riser, frame, mullions, fascia sign with brass trim
    m.mat(C_PLANKS, CF_TINT);
    m.box({o.x0 - 0.1f, 0.0f, 0.0f}, {o.x1 + 0.1f, y0, 0.1f}, 4);
    m.box({o.x0 - 0.1f, y0, -D}, {o.x0 + 0.08f, y1, 0.1f}, 16);
    m.box({o.x1 - 0.08f, y0, -D}, {o.x1 + 0.1f, y1, 0.1f}, 16);
    for (float x : {1.25f, 2.15f}) m.box({x - 0.04f, y0, -D}, {x + 0.04f, y1, -D + 0.08f}, 4 | 8 | 16);
    m.box({o.x0, 2.25f, -D}, {o.x1, 2.3f, -D + 0.08f}, 1 | 2 | 16);
    m.box({0.18f, 3.05f, 0.0f}, {3.22f, 3.85f, 0.16f});
    m.mat(C_BRASS);
    m.box({0.18f, 3.0f, 0.0f}, {3.22f, 3.06f, 0.2f});
    m.box({0.18f, 3.84f, 0.0f}, {3.22f, 3.9f, 0.2f});
    for (int i = 0; i < 6; ++i) m.box({0.55f + float(i) * 0.4f, 3.3f, 0.16f}, {0.8f + float(i) * 0.4f, 3.62f, 0.19f}, 16);
    m.mat(C_PLANKS, CF_TINT, {0.92f, 0.88f, 0.84f});
    m.quadAuto({0.20f, 3.02f, 0.04f}, {BAY_W - 0.20f, 3.02f, 0.04f}, {BAY_W - 0.20f, 2.62f, 0.72f}, {0.20f, 2.62f, 0.72f}, {0, 1, 1});
    m.quadAuto({BAY_W - 0.20f, 2.98f, 0.04f}, {0.20f, 2.98f, 0.04f}, {0.20f, 2.58f, 0.72f}, {BAY_W - 0.20f, 2.58f, 0.72f}, {0, -1, -1});
    m.box({0.20f, 2.48f, 0.70f}, {BAY_W - 0.20f, 2.64f, 0.74f});
    m.mat(C_BRASS);
    m.box({0.20f, 2.46f, 0.72f}, {BAY_W - 0.20f, 2.50f, 0.76f});
    m.mat(C_IRON);
    for (float x : {0.28f, BAY_W - 0.28f}) m.tube({x, 2.45f, 0.04f}, {x, 2.64f, 0.70f}, 0.025f, 0.025f, 6, true);
    m.mat(C_BRASS);
    m.tube({BAY_W - 0.10f, 2.86f, 0.06f}, {BAY_W - 0.10f, 2.90f, 0.30f}, 0.022f, 0.018f, 6, true);
    m.tube({BAY_W - 0.10f, 2.62f, 0.28f}, {BAY_W - 0.10f, 2.67f, 0.28f}, 0.055f, 0.075f, 6, true);
    m.tube({BAY_W - 0.10f, 2.92f, 0.28f}, {BAY_W - 0.10f, 3.06f, 0.28f}, 0.11f, 0.02f, 6, true);
    m.mat(C_GLASS, CF_LAMP | CF_GLASS);
    m.tube({BAY_W - 0.10f, 2.67f, 0.28f}, {BAY_W - 0.10f, 2.92f, 0.28f}, 0.068f, 0.088f, 6, false);
    bayTrim(m, H, true);
    M far;
    far.d = procQuad(C_BRICK, BAY_W, H, o.x0, y0, o.x1, y1);
    far.mat(C_PLANKS, CF_TINT);
    far.box({0.18f, 3.05f, 0.0f}, {3.22f, 3.85f, 0.16f}, 16);
    KitPiece k = bayPiece(std::move(m.d), {});
    k.lod[1] = std::move(far.d);
    return k;
}

KitPiece doorBay() {
    M m;
    const float H = CityPlan::GROUND_STOREY, D = 0.35f;
    const Opening o{1.05f, 2.35f};
    const float y1 = 2.7f, arch = 0.5f;
    panel(m, C_BRICK, BAY_W, H, {o}, 0.0f, y1, arch, D, true);
    // door leaves cover the glass below the fanlight
    m.mat(C_PLANKS, CF_TINT, {1, 1, 1}, 0.85f);
    m.box({o.x0, 0.0f, -D}, {o.x1, y1, -D + 0.06f}, 16);
    m.mat(C_PLANKS, CF_TINT, {0.7f, 0.7f, 0.7f});
    for (float y : {0.6f, 1.6f}) m.box({o.x0 + 0.12f, y, -D + 0.06f}, {o.x1 - 0.12f, y + 0.7f, -D + 0.09f}, 16);
    m.box({(o.x0 + o.x1) / 2 - 0.02f, 0.0f, -D + 0.06f}, {(o.x0 + o.x1) / 2 + 0.02f, y1, -D + 0.1f}, 16);
    m.mat(C_BRASS);
    m.box({1.62f, 1.05f, -D + 0.09f}, {1.66f, 1.25f, -D + 0.14f}, 16);
    m.box({1.74f, 1.05f, -D + 0.09f}, {1.78f, 1.25f, -D + 0.14f}, 16);
    lintel(m, o, y1 + arch, true);
    m.mat(C_STONE, 0, {0.8f, 0.78f, 0.74f});
    m.box({0.85f, 0.0f, -0.05f}, {2.55f, 0.17f, 0.45f});
    bayTrim(m, H, true);
    M far;
    far.d = procQuad(C_BRICK, BAY_W, H, o.x0, 0.0f, o.x1, y1 + arch);
    far.mat(C_STONE, 0, {0.8f, 0.78f, 0.74f});
    far.box({0.85f, 0.0f, -0.05f}, {2.55f, 0.17f, 0.45f}, 16);
    KitPiece k = bayPiece(std::move(m.d), {});
    k.lod[1] = std::move(far.d);
    return k;
}

KitPiece doorBayOpen() {
    M m;
    const float H = CityPlan::GROUND_STOREY, D = 0.35f;
    const Opening o{1.05f, 2.35f};
    const float y1 = 2.7f, arch = 0.5f;
    panel(m, C_BRICK, BAY_W, H, {o}, 0.0f, y1, arch, D, false);
    lintel(m, o, y1 + arch, true);
    m.mat(C_STONE, 0, {0.8f, 0.78f, 0.74f});
    m.box({o.x0, 0.0f, -D}, {o.x1, 0.095f, 0.2f});
    M far;
    far.d = procQuad(C_BRICK, BAY_W, H, o.x0, 0.0f, o.x1, y1 + arch);
    KitPiece k = bayPiece(std::move(m.d), {});
    k.lod[1] = std::move(far.d);
    return k;
}

KitPiece archBay() {
    M m;
    const float H = CityPlan::GROUND_STOREY, D = 0.3f;
    const Opening o{0.3f, 3.1f};
    const float y1 = 2.9f, arch = 1.0f;
    panel(m, C_BRICK, BAY_W, H, {o}, 0.0f, y1, arch, D, false);
    // passage into the yard: dark vault and back wall, wrought iron gate
    m.mat(C_BRICK, 0, {0.45f, 0.42f, 0.4f}, 0.35f);
    m.quad({o.x0, 0, -4.0f}, {o.x1, 0, -4.0f}, {o.x1, y1 + arch, -4.0f}, {o.x0, y1 + arch, -4.0f}, {0, 0, 1});
    m.quad({o.x0, 0, -D}, {o.x0, 0, -4.0f}, {o.x0, y1 + arch, -4.0f}, {o.x0, y1 + arch, -D}, {1, 0, 0});
    m.quad({o.x1, 0, -4.0f}, {o.x1, 0, -D}, {o.x1, y1 + arch, -D}, {o.x1, y1 + arch, -4.0f}, {-1, 0, 0});
    m.quad({o.x0, y1 + arch, -D}, {o.x0, y1 + arch, -4.0f}, {o.x1, y1 + arch, -4.0f}, {o.x1, y1 + arch, -D}, {0, -1, 0});
    m.mat(C_COBBLE, 0, {0.7f, 0.7f, 0.7f}, 0.5f);
    m.quad({o.x0, 0.01f, -D}, {o.x1, 0.01f, -D}, {o.x1, 0.01f, -4.0f}, {o.x0, 0.01f, -4.0f}, {0, 1, 0});
    m.mat(C_IRON);
    for (float x = o.x0 + 0.15f; x < o.x1; x += 0.16f) m.tube({x, 0, -0.15f}, {x, y1, -0.15f}, 0.02f, 0.02f, 4, false);
    m.box({o.x0, 1.0f, -0.18f}, {o.x1, 1.06f, -0.12f}, 1 | 2);
    m.box({o.x0, y1 - 0.06f, -0.18f}, {o.x1, y1, -0.12f}, 1 | 2);
    lintel(m, o, y1 + arch, true);
    M far;
    far.mat(C_BRICK);
    panel(far, C_BRICK, BAY_W, H, {o}, 0.0f, y1, arch, D, false);
    far.mat(C_BRICK, 0, {0.3f, 0.28f, 0.26f}, 0.3f);
    far.quad({o.x0, 0, -D}, {o.x1, 0, -D}, {o.x1, y1 + arch, -D}, {o.x0, y1 + arch, -D}, {0, 0, 1});
    KitPiece k = bayPiece(std::move(m.d), {});
    k.lod[1] = std::move(far.d);
    return k;
}

KitPiece factoryBay(bool gate, bool open = false) {
    M m;
    const float W = FACTORY_BAY_W, H = FACTORY_H, D = 0.3f;
    // pilasters at the bay edges
    m.mat(C_BRICK);
    m.box({0.0f, 0.0f, 0.0f}, {0.45f, H, 0.28f}, 4 | 16);
    m.box({W - 0.45f, 0.0f, 0.0f}, {W, H, 0.28f}, 4 | 16);
    if (gate) {
        const Opening o = open ? Opening{1.3f, 4.7f} : Opening{0.9f, 5.1f};
        const float y1 = 5.4f, arch = 1.6f;
        panel(m, C_BRICK, W, H, {o}, 0.0f, y1, arch, D, !open);
        if (!open) {
            m.mat(C_IRON, 0, {0.9f, 0.85f, 0.8f}, 0.9f);
            m.box({o.x0, 0.0f, -D}, {o.x1, y1, -D + 0.08f}, 16);
            for (float y = 0.4f; y < y1; y += 1.0f) m.box({o.x0, y, -D + 0.08f}, {o.x1, y + 0.12f, -D + 0.12f}, 16);
            m.box({2.97f, 0.0f, -D + 0.08f}, {3.03f, y1, -D + 0.13f}, 16);
            joinery(m, o, y1, y1 + arch, D, 3, 0);
        }
        lintel(m, o, y1 + arch, true);
        M far;
        far.mat(C_BRICK);
        far.box({0.0f, 0.0f, 0.0f}, {0.45f, H, 0.28f}, 4 | 16);
        far.box({W - 0.45f, 0.0f, 0.0f}, {W, H, 0.28f}, 4 | 16);
        panel(far, C_BRICK, W, H, {o}, 0.0f, y1, arch, 0.1f, false);
        if (!open) {
            far.mat(C_IRON, 0, {0.9f, 0.85f, 0.8f}, 0.9f);
            far.quad({o.x0, 0, -0.1f}, {o.x1, 0, -0.1f}, {o.x1, y1 + arch, -0.1f}, {o.x0, y1 + arch, -0.1f}, {0, 0, 1});
        }
        KitPiece k = bayPiece(std::move(m.d), {});
        k.lod[1] = std::move(far.d);
        k.lodDistance[0] = 70;
        return k;
    }
    const Opening o{1.0f, 5.0f};
    const float y0 = 1.6f, y1 = 8.3f, arch = 1.5f;
    panel(m, C_BRICK, W, H, {o}, y0, y1, arch, D, true);
    // cast-iron glazing grid
    m.mat(C_IRON, 0, {0.8f, 0.8f, 0.8f});
    const float z = -D + 0.02f;
    for (int i = 1; i < 6; ++i) {
        const float x = o.x0 + (o.x1 - o.x0) * float(i) / 6.0f;
        m.box({x - 0.03f, y0, z}, {x + 0.03f, y1 + arch * 0.9f, z + 0.05f}, 4 | 8 | 16);
    }
    for (float y = y0 + 0.75f; y < y1 + arch * 0.6f; y += 0.75f) m.box({o.x0, y - 0.03f, z}, {o.x1, y + 0.03f, z + 0.05f}, 1 | 2 | 16);
    sill(m, o, y0);
    lintel(m, o, y1 + arch, true);
    M far;
    far.d = procQuad(C_BRICK, W, H, o.x0, y0, o.x1, y1 + arch);
    far.mat(C_BRICK);
    far.box({0.0f, 0.0f, 0.0f}, {0.45f, H, 0.28f}, 4 | 16);
    far.box({W - 0.45f, 0.0f, 0.0f}, {W, H, 0.28f}, 4 | 16);
    KitPiece k = bayPiece(std::move(m.d), {});
    k.lod[1] = std::move(far.d);
    k.lodDistance[0] = 70;
    return k;
}

// ------------------------------------------------------------------ building parts

KitPiece single(MeshData d, bool shadow = true, float maxDist = 1500) {
    KitPiece k;
    k.lod[0] = std::move(d);
    k.lodDistance[0] = 1e9f, k.lodDistance[1] = 1e9f;
    k.maxDistance = maxDist;
    k.castsShadow = shadow;
    return k;
}
KitPiece twoLod(MeshData near, MeshData far, float lod1, float maxDist, bool shadow = true) {
    KitPiece k;
    k.lod[0] = std::move(near);
    k.lod[1] = std::move(far);
    k.lodDistance[0] = lod1, k.lodDistance[1] = 1e9f;
    k.maxDistance = maxDist;
    k.castsShadow = shadow;
    return k;
}
/** Small prop: LOD0 near, LOD1 simplified, nothing beyond `maxDist`. */
KitPiece prop(MeshData near, MeshData far, float lod1, float maxDist) { return twoLod(std::move(near), std::move(far), lod1, maxDist); }

const Vec3 TRIM{0.9f, 0.86f, 0.78f};

MeshData unitBox(int layer) {
    M m;
    m.mat(layer);
    m.box({-0.5f, 0, -0.5f}, {0.5f, 1, 0.5f});
    return std::move(m.d);
}

/** Strip along local x in [0,1] (scaled to the side length), profile in y (up) and z (out). */
MeshData strip(int kind, bool detailed) {
    M m;
    switch (kind) {
        case 0:  // plinth
            m.mat(C_STONE, 0, {0.62f, 0.6f, 0.57f});
            m.box({0, 0, -0.02f}, {1, 0.75f, 0.08f}, 1 | 2 | 4 | 16);
            break;
        case 1:  // belt course
            m.mat(C_STONE, 0, TRIM);
            m.box({0, -0.13f, -0.02f}, {1, 0.13f, 0.1f}, 1 | 2 | 16);
            break;
        case 2:  // cornice
            m.mat(C_STONE, 0, TRIM);
            if (detailed) {
                m.box({0, 0.0f, -0.02f}, {1, 0.22f, 0.12f}, 1 | 2 | 16);
                m.box({0, 0.22f, -0.02f}, {1, 0.42f, 0.3f}, 1 | 2 | 16);
                m.box({0, 0.42f, -0.02f}, {1, 0.62f, 0.48f}, 1 | 2 | 16);
            } else {
                m.box({0, 0.0f, -0.02f}, {1, 0.62f, 0.45f}, 1 | 2 | 16);
            }
            break;
        default:  // parapet with coping (inside the lot)
            m.mat(C_BRICK);
            m.box({0, 0, -0.3f}, {1, 1.1f, 0.0f}, 1 | 2 | 4 | 8);
            m.mat(C_STONE, 0, {0.7f, 0.68f, 0.64f});
            m.box({0, 1.1f, -0.36f}, {1, 1.24f, 0.06f}, 1 | 2);
            break;
    }
    return std::move(m.d);
}

MeshData gableRoof() {
    M m;
    const float o = 0.05f;  // eave overhang (unit span)
    m.mat(C_SLATE);
    for (int s = -1; s <= 1; s += 2) {
        const float f = float(s);
        m.quadAuto({0, -0.08f, (0.5f + o) * f}, {1, -0.08f, (0.5f + o) * f}, {1, 1, 0}, {0, 1, 0}, {0, 1, f});
        m.mat(C_PLANKS, CF_TINT, {0.5f, 0.5f, 0.5f}, 0.6f);
        m.quad({0, -0.08f, (0.5f + o) * f}, {1, -0.08f, (0.5f + o) * f}, {1, -0.08f, 0.5f * f}, {0, -0.08f, 0.5f * f}, {0, -1, 0});
        m.mat(C_SLATE);
    }
    m.mat(C_BRICK);
    m.tri({0, -0.08f, -0.5f}, {0, -0.08f, 0.5f}, {0, 1, 0}, {-1, 0, 0});
    m.tri({1, -0.08f, -0.5f}, {1, -0.08f, 0.5f}, {1, 1, 0}, {1, 0, 0});
    m.mat(C_IRON);
    m.box({0, 0.97f, -0.02f}, {1, 1.03f, 0.02f}, 1 | 2 | 4);
    return std::move(m.d);
}

MeshData mansardSide() {
    M m;
    m.mat(C_SLATE);
    m.quadAuto({0, 0, 0}, {1, 0, 0}, {1, MANSARD_UP, -MANSARD_IN}, {0, MANSARD_UP, -MANSARD_IN}, {0, 0.4f, 1});
    m.mat(C_IRON);
    m.box({0, MANSARD_UP - 0.05f, -MANSARD_IN - 0.02f}, {1, MANSARD_UP + 0.08f, -MANSARD_IN + 0.08f}, 1 | 2 | 4);
    return std::move(m.d);
}
MeshData mansardCorner() {
    M m;
    m.mat(C_SLATE);
    m.tri({0, 0, 0}, {MANSARD_IN, 0, 0}, {MANSARD_IN, MANSARD_UP, -MANSARD_IN}, {0, 0.4f, 1});
    m.tri({0, 0, 0}, {MANSARD_IN, MANSARD_UP, -MANSARD_IN}, {0, 0, -MANSARD_IN}, {-1, 0.4f, 0});
    return std::move(m.d);
}
KitPiece dormer() {
    M m;
    const float zf = -0.45f, zb = -MANSARD_IN, hx = 0.65f, y0 = 0.9f, y1 = 2.9f;
    const Opening o{-0.38f, 0.38f};
    // front wall with window (panel spans x in [0,W]: shift by building the panel in place)
    M p;
    panel(p, C_PLANKS, 2 * hx, y1 - y0, {{o.x0 + hx, o.x1 + hx}}, 0.4f, 1.6f, 0.0f, 0.12f, true, {0.45f, 0.45f, 0.45f});
    joinery(p, {o.x0 + hx, o.x1 + hx}, 0.4f, 1.6f, 0.12f, 1, 1.2f);
    m.d.append(p.d, Mat4::translate({-hx, y0, zf}));
    m.mat(C_SLATE);
    m.quad({hx, y0, zf}, {hx, y0, zb}, {hx, y1, zb}, {hx, y1, zf}, {1, 0, 0});
    m.quad({-hx, y0, zb}, {-hx, y0, zf}, {-hx, y1, zf}, {-hx, y1, zb}, {-1, 0, 0});
    m.quadAuto({-hx - 0.12f, y1, zf + 0.1f}, {0, y1 + 0.55f, zf + 0.1f}, {0, y1 + 0.55f, zb}, {-hx - 0.12f, y1, zb}, {-1, 1, 0});
    m.quadAuto({0, y1 + 0.55f, zf + 0.1f}, {hx + 0.12f, y1, zf + 0.1f}, {hx + 0.12f, y1, zb}, {0, y1 + 0.55f, zb}, {1, 1, 0});
    m.mat(C_PLANKS, CF_TINT, {0.45f, 0.45f, 0.45f});
    m.tri({-hx, y1, zf}, {hx, y1, zf}, {0, y1 + 0.5f, zf}, {0, 0, 1});
    M far;
    far.mat(C_SLATE);
    far.box({-hx, y0, zb}, {hx, y1, zf}, 4 | 16);
    far.mat(C_GLASS, CF_GLASS);
    far.quad({o.x0, y0 + 0.4f, zf + 0.01f}, {o.x1, y0 + 0.4f, zf + 0.01f}, {o.x1, y0 + 1.6f, zf + 0.01f}, {o.x0, y0 + 1.6f, zf + 0.01f},
             {0, 0, 1});
    KitPiece k = twoLod(std::move(m.d), std::move(far.d), 50, 600, true);
    return k;
}

MeshData sawTooth() {
    M m;
    m.mat(C_SLATE);
    m.quadAuto({0, 0, 0}, {1, 0, 0}, {1, 1, 1}, {0, 1, 1}, {0, 1, -1});
    m.mat(C_GLASS, CF_GLASS);
    m.quad({0, 0.08f, 1}, {1, 0.08f, 1}, {1, 0.92f, 1}, {0, 0.92f, 1}, {0, 0, 1});
    m.mat(C_IRON);
    m.quad({0, 0, 1}, {1, 0, 1}, {1, 0.08f, 1}, {0, 0.08f, 1}, {0, 0, 1});
    m.quad({0, 0.92f, 1}, {1, 0.92f, 1}, {1, 1, 1}, {0, 1, 1}, {0, 0, 1});
    m.mat(C_BRICK);
    m.tri({0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {-1, 0, 0});
    m.tri({1, 0, 0}, {1, 0, 1}, {1, 1, 1}, {1, 0, 0});
    return std::move(m.d);
}

MeshData domeDrum(int segs) {
    M m;
    m.mat(C_BRICK);
    m.tube({0, 0, 0}, {0, 1, 0}, 1.0f, 1.0f, segs, false);
    m.mat(C_STONE, 0, TRIM);
    m.tube({0, 0.86f, 0}, {0, 1.0f, 0}, 1.07f, 1.07f, segs, true);
    m.tube({0, 0.0f, 0}, {0, 0.12f, 0}, 1.05f, 1.05f, segs, false);
    if (segs >= 16) {
        // round windows around the drum
        for (int i = 0; i < 8; ++i) {
            const float t = float(i) / 8.0f * 2 * PI;
            const Vec3 dir{std::cos(t), 0, -std::sin(t)};
            m.mat(C_GLASS, CF_GLASS);
            m.tube(Vec3{0, 0.5f, 0} + dir * 0.99f, Vec3{0, 0.5f, 0} + dir * 1.01f, 0.17f, 0.17f, 10, true);
            m.mat(C_BRASS);
            m.tube(Vec3{0, 0.5f, 0} + dir * 0.99f, Vec3{0, 0.5f, 0} + dir * 1.04f, 0.2f, 0.2f, 10, false);
        }
    }
    return std::move(m.d);
}
MeshData domeTop(int segs, int rings) {
    M m;
    m.mat(C_BRASS, CF_MESHUV);
    m.dome({0, 0, 0}, 1.0f, segs, rings, 1.15f);
    // ribs
    if (segs >= 16)
        for (int i = 0; i < 8; ++i) {
            const float t = float(i) / 8.0f * 2 * PI;
            for (int j = 0; j < 6; ++j) {
                const float a0 = float(j) / 6.0f * PI / 2, a1 = float(j + 1) / 6.0f * PI / 2;
                const Vec3 p0{std::cos(a0) * std::cos(t), std::sin(a0) * 1.15f, -std::cos(a0) * std::sin(t)};
                const Vec3 p1{std::cos(a1) * std::cos(t), std::sin(a1) * 1.15f, -std::cos(a1) * std::sin(t)};
                m.tube(p0 * 1.01f, p1 * 1.01f, 0.025f, 0.025f, 4, false);
            }
        }
    // lantern and spire
    m.mat(C_BRASS, CF_MESHUV);
    m.tube({0, 1.1f, 0}, {0, 1.45f, 0}, 0.16f, 0.16f, segs / 2, false);
    m.mat(C_GLASS, CF_LAMP);
    m.tube({0, 1.17f, 0}, {0, 1.38f, 0}, 0.165f, 0.165f, segs / 2, false);
    m.mat(C_BRASS, CF_MESHUV);
    m.tube({0, 1.45f, 0}, {0, 1.75f, 0}, 0.2f, 0.0f, segs / 2, true);
    m.tube({0, 1.75f, 0}, {0, 2.1f, 0}, 0.02f, 0.01f, 4, false);
    return std::move(m.d);
}

MeshData chimneyStack() {
    M m;
    m.mat(C_BRICK, 0, {0.85f, 0.8f, 0.78f});
    m.box({-0.45f, -3.5f, -0.3f}, {0.45f, -0.6f, 0.3f});
    m.mat(C_STONE, 0, {0.5f, 0.48f, 0.46f});
    m.box({-0.52f, -0.75f, -0.37f}, {0.52f, -0.6f, 0.37f});
    m.mat(C_BRICK, CF_MESHUV, {0.8f, 0.55f, 0.45f});
    for (float x : {-0.2f, 0.2f}) m.tube({x, -0.6f, 0}, {x, -0.05f, 0}, 0.11f, 0.09f, 8, true);
    return std::move(m.d);
}

MeshData wallPipe(int segs) {
    M m;
    m.mat(C_IRON, 0, {0.55f, 0.55f, 0.55f});  // cast-iron downpipe (brass stays for domes, valves and fittings)
    m.tube({0, 0, 0.14f}, {0, 1, 0.14f}, 0.075f, 0.075f, segs, false);
    if (segs > 4) {
        m.mat(C_IRON);
        for (float y = 0.08f; y < 1.0f; y += 0.18f) m.box({-0.09f, y, 0.0f}, {0.09f, y + 0.012f, 0.24f}, 16);
    }
    return std::move(m.d);
}

MeshData hangingSign() {
    M m;
    m.mat(C_IRON);
    m.box({-0.03f, -0.03f, 0.0f}, {0.03f, 0.03f, 1.05f}, 16);
    m.tube({0, -0.03f, 0.05f}, {0, -0.5f, 0.0f}, 0.012f, 0.012f, 4, false);
    for (float z : {0.3f, 0.9f}) m.tube({0, -0.03f, z}, {0, -0.12f, z}, 0.01f, 0.01f, 4, false);
    m.mat(C_PLANKS, CF_TINT);
    m.box({-0.04f, -0.85f, 0.25f}, {0.04f, -0.12f, 0.95f});
    m.mat(C_BRASS);
    m.box({-0.06f, -0.6f, 0.4f}, {0.06f, -0.35f, 0.8f}, 0);
    return std::move(m.d);
}

/** Gear wheel in the xy plane facing +z: radius 1 (tips), thickness 0.18. */
void gear(M& m, Vec3 c, float r, int teeth, float thick, bool detailed) {
    const Vec3 Z{0, 0, 1};
    const int rimSegs = detailed ? teeth * 2 : teeth;
    const float rim = r * 0.82f;
    for (int i = 0; i < rimSegs; ++i) {
        const float t = (float(i) + 0.5f) / float(rimSegs) * 2 * PI;
        const Vec3 X{-std::sin(t), std::cos(t), 0}, Y{std::cos(t), std::sin(t), 0};
        m.obox(c + Y * rim, X, Y, Z, rim * std::sin(PI / float(rimSegs)) * 1.05f, r * 0.08f, thick / 2);
    }
    for (int i = 0; i < teeth; ++i) {
        const float t = float(i) / float(teeth) * 2 * PI;
        const Vec3 X{-std::sin(t), std::cos(t), 0}, Y{std::cos(t), std::sin(t), 0};
        m.obox(c + Y * (r * 0.93f), X, Y, Z, r * 0.07f, r * 0.08f, thick / 2);
    }
    for (int i = 0; i < 6; ++i) {
        const float t = float(i) / 6.0f * 2 * PI;
        const Vec3 X{-std::sin(t), std::cos(t), 0}, Y{std::cos(t), std::sin(t), 0};
        m.obox(c + Y * (rim * 0.5f), X, Y, Z, r * 0.05f, rim * 0.48f, thick * 0.35f);
    }
    m.tube(c - Z * (thick * 0.7f), c + Z * (thick * 0.7f), r * 0.16f, r * 0.16f, detailed ? 12 : 6, true);
}

MeshData gearPiece(bool detailed) {
    M m;
    m.mat(C_BRASS);
    gear(m, {0, 0, 0.12f}, 1.0f, 14, 0.18f, detailed);
    return std::move(m.d);
}

MeshData catwalk() {
    M m;
    m.mat(C_IRON, 0, {0.8f, 0.8f, 0.8f});
    m.box({0, -0.06f, 0.0f}, {1, 0.0f, 1.1f}, 1 | 2 | 16);
    m.box({0, 1.0f, 1.04f}, {1, 1.05f, 1.1f}, 1 | 2);
    m.box({0, 0.5f, 1.05f}, {1, 0.53f, 1.08f}, 1 | 2);
    for (float x = 0.0f; x <= 1.0f; x += 0.125f) m.box({x - 0.002f, -0.4f, 0.0f}, {x + 0.002f, 0.0f, 0.05f}, 16);
    for (float x = 0.0f; x <= 1.0f; x += 0.0625f) m.box({x - 0.0015f, 0.0f, 1.04f}, {x + 0.0015f, 1.0f, 1.1f}, 4 | 8);
    return std::move(m.d);
}

MeshData cobbles() {
    M m;
    m.mat(C_COBBLE, CF_TERRAIN);
    const int N = 16;
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            const float x0 = -0.5f + float(i) / float(N), x1 = -0.5f + float(i + 1) / float(N);
            const float z0 = -0.5f + float(j) / float(N), z1 = -0.5f + float(j + 1) / float(N);
            m.quad({x0, 0.065f, z1}, {x1, 0.065f, z1}, {x1, 0.065f, z0}, {x0, 0.065f, z0}, {0, 1, 0});
        }
    return std::move(m.d);
}

MeshData sidewalkSlab() {
    M m;
    m.mat(C_STONE, CF_TERRAIN);
    const int N = 20;
    const float y0 = -2.5f, y1 = 1.45f;
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            const float x0 = -0.5f + float(i) / float(N), x1 = -0.5f + float(i + 1) / float(N);
            const float z0 = -0.5f + float(j) / float(N), z1 = -0.5f + float(j + 1) / float(N);
            m.quad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, {0, 1, 0});
        }
    for (int i = 0; i < N; ++i) {
        const float a = -0.5f + float(i) / float(N), b = -0.5f + float(i + 1) / float(N);
        m.quad({b, y0, -0.5f}, {a, y0, -0.5f}, {a, y1, -0.5f}, {b, y1, -0.5f}, {0, 0, -1});
        m.quad({a, y0, 0.5f}, {b, y0, 0.5f}, {b, y1, 0.5f}, {a, y1, 0.5f}, {0, 0, 1});
        m.quad({-0.5f, y0, a}, {-0.5f, y0, b}, {-0.5f, y1, b}, {-0.5f, y1, a}, {-1, 0, 0});
        m.quad({0.5f, y0, b}, {0.5f, y0, a}, {0.5f, y1, a}, {0.5f, y1, b}, {1, 0, 0});
    }
    return std::move(m.d);
}

MeshData rails() {
    M m;
    const int N = 24;
    for (int i = 0; i < N; ++i) {
        const float x0 = float(i) / float(N), x1 = float(i + 1) / float(N);
        for (float z : {-0.72f, 0.72f}) {
            m.mat(C_IRON, CF_TERRAIN, {1.2f, 1.15f, 1.1f});
            m.box({x0, 0.070f, z - 0.035f}, {x1, 0.100f, z + 0.035f}, 1 | 2 | 4);
            m.mat(C_STONE, CF_TERRAIN, {0.45f, 0.43f, 0.4f});
            m.box({x0, 0.065f, z - 0.12f}, {x1, 0.080f, z - 0.035f}, 1 | 2 | 4);
            m.box({x0, 0.065f, z + 0.035f}, {x1, 0.080f, z + 0.12f}, 1 | 2 | 4);
        }
    }
    return std::move(m.d);
}

MeshData terraceRail() {
    M m;
    m.mat(C_STONE, CF_TERRAIN, {0.72f, 0.7f, 0.68f});
    for (int i = 0; i < 4; ++i) {
        const float x0 = -2.0f + float(i), x1 = x0 + 1.0f;
        m.box({x0, -0.6f, -0.18f}, {x1, 0.42f, 0.18f}, 4);
        m.box({x0, 0.42f, -0.22f}, {x1, 0.50f, 0.22f});
    }
    for (float x : {-1.92f, 1.92f}) {
        m.mat(C_STONE, CF_TERRAIN, {0.76f, 0.74f, 0.72f});
        m.box({x - 0.20f, -0.6f, -0.24f}, {x + 0.20f, 1.05f, 0.24f}, 4);
        m.mat(C_BRASS, CF_TERRAIN);
        m.box({x - 0.14f, 1.05f, -0.14f}, {x + 0.14f, 1.16f, 0.14f});
    }
    m.mat(C_IRON, CF_TERRAIN, {0.7f, 0.7f, 0.72f});
    for (int i = 0; i < 4; ++i) {
        const float x0 = -1.72f + float(i) * 0.86f, x1 = x0 + 0.86f;
        m.box({x0, 0.94f, -0.05f}, {x1, 1.00f, 0.05f});
    }
    for (int i = 0; i <= 10; ++i) {
        const float x = -1.6f + float(i) * 0.32f;
        m.box({x - 0.025f, 0.50f, -0.025f}, {x + 0.025f, 0.94f, 0.025f}, 4 | 8);
    }
    return std::move(m.d);
}

MeshData entryStoop() {
    M m;
    m.mat(C_STONE, 0, {0.74f, 0.72f, 0.7f});
    m.box({-0.5f, -1.0f, 0.0f}, {0.5f, 0.0f, 0.34f}, 4);
    m.box({-0.5f, -1.0f, 0.34f}, {0.5f, -0.33f, 0.67f}, 4);
    m.box({-0.5f, -1.0f, 0.67f}, {0.5f, -0.66f, 1.0f}, 4);
    m.mat(C_STONE, 0, {0.62f, 0.6f, 0.58f});
    m.box({-0.5f, -1.0f, 0.0f}, {-0.43f, 0.15f, 1.0f}, 4);
    m.box({0.43f, -1.0f, 0.0f}, {0.5f, 0.15f, 1.0f}, 4);
    return std::move(m.d);
}

MeshData gateTower(bool detailed) {
    M m;
    m.mat(C_STONE, 0, {0.62f, 0.6f, 0.58f});
    m.box({-2.6f, 0, -2.6f}, {2.6f, 12.0f, 2.6f}, 4);
    m.box({-2.9f, 0, -2.9f}, {2.9f, 1.2f, 2.9f}, 4 | 8);
    m.box({-2.85f, 11.4f, -2.85f}, {2.85f, 12.2f, 2.85f}, 4);
    m.mat(C_SLATE);
    const Vec3 apex{0, 16.5f, 0};
    for (int s = 0; s < 4; ++s) {
        const float a = float(s) * PI / 2;
        const Vec3 X{std::cos(a), 0, -std::sin(a)}, Z{std::sin(a), 0, std::cos(a)};
        m.tri(Z * 2.95f - X * 2.95f + Vec3{0, 12.2f, 0}, Z * 2.95f + X * 2.95f + Vec3{0, 12.2f, 0}, apex, Z + Vec3{0, 0.6f, 0});
    }
    m.mat(C_BRASS, CF_MESHUV);
    m.tube({0, 16.4f, 0}, {0, 17.6f, 0}, 0.06f, 0.02f, 6, false);
    if (detailed)
        for (int s = 0; s < 4; ++s) {
            const float a = float(s) * PI / 2;
            const Vec3 X{std::cos(a), 0, -std::sin(a)}, Z{std::sin(a), 0, std::cos(a)};
            m.mat(C_STONE, 0, {0.2f, 0.2f, 0.2f}, 0.4f);
            m.obox(Z * 2.61f + Vec3{0, 8.5f, 0}, X, {0, 1, 0}, Z, 0.25f, 0.8f, 0.02f);  // arrow slit
            m.mat(C_GLASS, CF_LAMP);
            m.obox(Z * 2.62f + Vec3{0, 5.0f, 0}, X, {0, 1, 0}, Z, 0.3f, 0.5f, 0.02f);
        }
    return std::move(m.d);
}

// ------------------------------------------------------------------ street furniture

MeshData gasLamp(int lod) {
    M m;
    const int s = lod == 0 ? 10 : 5;
    m.mat(C_IRON, CF_MESHUV);
    m.tube({0, 0, 0}, {0, 0.55f, 0}, 0.16f, 0.11f, s, true);
    m.tube({0, 0.55f, 0}, {0, 3.6f, 0}, 0.065f, 0.05f, s, false);
    if (lod == 0) {
        m.tube({0, 0.9f, 0}, {0, 1.0f, 0}, 0.09f, 0.09f, s, true);
        m.tube({-0.35f, 3.25f, 0}, {0.35f, 3.25f, 0}, 0.018f, 0.018f, 4, true);  // ladder bar
        m.tube({0, 3.55f, 0}, {0, 3.65f, 0}, 0.12f, 0.16f, s, true);
    }
    // lantern
    m.mat(C_GLASS, CF_LAMP | CF_GLASS);
    m.tube({0, 3.65f, 0}, {0, 4.15f, 0}, 0.17f, 0.22f, 6, false);
    m.mat(C_IRON, CF_MESHUV);
    m.tube({0, 4.15f, 0}, {0, 4.45f, 0}, 0.27f, 0.03f, 6, true);
    if (lod == 0) m.tube({0, 4.45f, 0}, {0, 4.6f, 0}, 0.03f, 0.01f, 4, false);
    return std::move(m.d);
}

MeshData steamVent() {
    M m;
    m.mat(C_IRON, CF_MESHUV, {0.9f, 0.85f, 0.8f});
    m.tube({0, -0.02f, 0}, {0, 0.035f, 0}, 0.55f, 0.52f, 14, true);
    m.mat(C_IRON, 0, {0.3f, 0.3f, 0.3f}, 0.5f);
    for (float x = -0.4f; x <= 0.41f; x += 0.1f) m.box({x - 0.025f, 0.035f, -0.45f}, {x + 0.025f, 0.045f, 0.45f}, 4);
    return std::move(m.d);
}

MeshData bench(bool detailed) {
    M m;
    m.mat(C_PLANKS, CF_TINT, {0.8f, 0.7f, 0.6f});
    for (int i = 0; i < (detailed ? 3 : 1); ++i) {
        const float z = detailed ? -0.2f + float(i) * 0.14f : -0.2f;
        m.box({-0.9f, 0.43f, z}, {0.9f, 0.47f, detailed ? z + 0.12f : 0.2f});
    }
    m.box({-0.9f, 0.55f, -0.27f}, {0.9f, 0.85f, -0.23f});
    m.mat(C_IRON);
    for (float x : {-0.75f, 0.75f}) {
        m.box({x - 0.03f, 0.0f, -0.22f}, {x + 0.03f, 0.43f, 0.18f});
        m.box({x - 0.03f, 0.43f, -0.29f}, {x + 0.03f, 0.88f, -0.25f});
    }
    return std::move(m.d);
}

MeshData marketStall(bool detailed) {
    M m;
    m.mat(C_PLANKS);
    for (float x : {-1.4f, 1.4f})
        for (float z : {-0.9f, 0.9f}) m.box({x - 0.06f, 0, z - 0.06f}, {x + 0.06f, z < 0 ? 2.3f : 2.6f, z + 0.06f}, 4);
    m.box({-1.45f, 0.85f, 0.4f}, {1.45f, 0.95f, 1.0f});
    m.box({-1.45f, 0.0f, 0.95f}, {1.45f, 0.85f, 1.0f}, 4);
    // canvas roof (striped by the tint palette)
    m.mat(C_STONE, CF_TINT, {1.1f, 1.05f, 1.0f});
    m.quadAuto({-1.6f, 2.3f, -1.2f}, {1.6f, 2.3f, -1.2f}, {1.6f, 2.6f, 1.2f}, {-1.6f, 2.6f, 1.2f}, {0, 1, 0});
    m.quadAuto({-1.6f, 2.299f, -1.2f}, {-1.6f, 2.599f, 1.2f}, {1.6f, 2.599f, 1.2f}, {1.6f, 2.299f, -1.2f}, {0, -1, 0});
    if (detailed) {
        m.quad({-1.6f, 2.6f, 1.2f}, {1.6f, 2.6f, 1.2f}, {1.6f, 2.3f, 1.2f}, {-1.6f, 2.3f, 1.2f}, {0, 0, 1});
        // goods: crates and sacks
        m.mat(C_PLANKS, 0, {0.9f, 0.8f, 0.7f});
        m.box({-1.2f, 0.95f, 0.45f}, {-0.6f, 1.25f, 0.95f});
        m.box({0.5f, 0.95f, 0.45f}, {1.1f, 1.2f, 0.9f});
        m.mat(C_BRASS);
        m.tube({-0.2f, 0.95f, 0.7f}, {-0.2f, 1.25f, 0.7f}, 0.14f, 0.1f, 8, true);
        m.tube({0.15f, 0.95f, 0.7f}, {0.15f, 1.15f, 0.7f}, 0.1f, 0.12f, 8, true);
        m.mat(C_GLASS, CF_LAMP);
        m.tube({0, 2.0f, 0.9f}, {0, 2.2f, 0.9f}, 0.08f, 0.1f, 6, true);
    }
    return std::move(m.d);
}

MeshData bollard() {
    M m;
    m.mat(C_IRON, CF_MESHUV);
    m.tube({0, 0, 0}, {0, 0.85f, 0}, 0.14f, 0.11f, 8, false);
    m.tube({0, 0.85f, 0}, {0, 0.95f, 0}, 0.13f, 0.06f, 8, true);
    return std::move(m.d);
}

MeshData crates() {
    M m;
    m.mat(C_PLANKS, 0, {0.95f, 0.85f, 0.7f});
    m.box({-0.5f, 0, -0.45f}, {0.5f, 0.9f, 0.45f}, 4);
    m.box({0.55f, 0, -0.35f}, {1.25f, 0.7f, 0.35f}, 4);
    m.box({-0.35f, 0.9f, -0.3f}, {0.3f, 1.5f, 0.3f}, 4);
    m.mat(C_IRON, CF_MESHUV);
    m.tube({-1.1f, 0, 0.1f}, {-1.1f, 1.0f, 0.1f}, 0.33f, 0.33f, 10, true);  // barrel
    return std::move(m.d);
}

MeshData monument(bool detailed) {
    M m;
    m.mat(C_STONE, 0, {0.75f, 0.73f, 0.7f});
    m.box({-2.6f, 0, -2.6f}, {2.6f, 0.5f, 2.6f}, 4);
    m.box({-1.9f, 0.5f, -1.9f}, {1.9f, 1.0f, 1.9f}, 4);
    m.box({-1.2f, 1.0f, -1.2f}, {1.2f, 3.4f, 1.2f}, 4);
    m.box({-1.4f, 3.4f, -1.4f}, {1.4f, 3.7f, 1.4f});
    m.mat(C_BRASS);
    gear(m, {0, 5.5f, 0.0f}, 1.9f, 16, 0.35f, detailed);
    gear(m, {1.7f, 4.4f, 0.0f}, 0.9f, 10, 0.25f, detailed);  // meshing side gear
    m.box({-0.35f, 3.7f, -0.3f}, {0.35f, 4.0f, 0.3f});
    m.mat(C_GLASS, CF_LAMP);  // furnace heart
    m.tube({0, 5.5f, -0.25f}, {0, 5.5f, 0.25f}, 0.32f, 0.32f, 12, true);
    if (detailed) {
        m.mat(C_IRON, CF_MESHUV);
        for (float x : {-1.0f, 1.0f})
            for (float z : {-1.0f, 1.0f}) {
                m.tube({x * 2.3f, 0.5f, z * 2.3f}, {x * 2.3f, 1.4f, z * 2.3f}, 0.08f, 0.06f, 8, false);
                m.mat(C_GLASS, CF_LAMP | CF_GLASS);
                m.tube({x * 2.3f, 1.4f, z * 2.3f}, {x * 2.3f, 1.7f, z * 2.3f}, 0.1f, 0.13f, 6, true);
                m.mat(C_IRON, CF_MESHUV);
            }
    }
    return std::move(m.d);
}

MeshData tramStop() {
    M m;
    m.mat(C_IRON, CF_MESHUV);
    for (float x : {-2.0f, 2.0f}) m.tube({x, 0, -0.6f}, {x, 2.9f, -0.6f}, 0.06f, 0.05f, 8, false);
    m.mat(C_GLASS, CF_GLASS);
    m.quadAuto({-2.4f, 2.9f, -1.0f}, {2.4f, 2.9f, -1.0f}, {2.4f, 3.1f, 0.6f}, {-2.4f, 3.1f, 0.6f}, {0, 1, 0});
    m.quadAuto({-2.4f, 2.899f, -1.0f}, {-2.4f, 3.099f, 0.6f}, {2.4f, 3.099f, 0.6f}, {2.4f, 2.899f, -1.0f}, {0, -1, 0});
    m.mat(C_IRON);
    m.box({-2.45f, 2.85f, -1.05f}, {2.45f, 2.92f, -0.95f});
    m.box({-2.45f, 3.05f, 0.55f}, {2.45f, 3.12f, 0.65f});
    m.mat(C_PLANKS, CF_TINT, {0.8f, 0.7f, 0.6f});
    m.box({-1.6f, 0.43f, -0.65f}, {1.6f, 0.48f, -0.3f});
    m.mat(C_BRASS);
    m.box({2.0f, 2.2f, -0.65f}, {2.55f, 2.7f, -0.6f});  // route plate
    m.tube({2.6f, 0, 0.2f}, {2.6f, 2.6f, 0.2f}, 0.04f, 0.04f, 6, false);
    m.tube({2.6f, 2.6f, 0.2f}, {2.6f, 2.75f, 0.2f}, 0.22f, 0.22f, 12, true);
    return std::move(m.d);
}

MeshData guardPost() {
    M m;
    m.mat(C_PLANKS, CF_TINT, {0.7f, 0.65f, 0.6f});
    m.box({-0.7f, 0, -0.7f}, {0.7f, 2.4f, -0.5f}, 4);
    m.box({-0.7f, 0, -0.5f}, {-0.5f, 2.4f, 0.7f}, 4);
    m.box({0.5f, 0, -0.5f}, {0.7f, 2.4f, 0.7f}, 4);
    m.box({-0.7f, 2.4f, -0.7f}, {0.7f, 2.6f, 0.7f});
    m.mat(C_IRON);
    const Vec3 apex{0, 3.3f, 0};
    for (int s = 0; s < 4; ++s) {
        const float a = float(s) * PI / 2;
        const Vec3 X{std::cos(a), 0, -std::sin(a)}, Z{std::sin(a), 0, std::cos(a)};
        m.tri(Z * 0.85f - X * 0.85f + Vec3{0, 2.6f, 0}, Z * 0.85f + X * 0.85f + Vec3{0, 2.6f, 0}, apex, Z + Vec3{0, 0.8f, 0});
    }
    m.mat(C_GLASS, CF_LAMP | CF_GLASS);
    m.tube({0.55f, 2.0f, 0.85f}, {0.55f, 2.3f, 0.85f}, 0.09f, 0.11f, 6, true);
    m.mat(C_IRON);
    m.box({0.52f, 2.3f, 0.7f}, {0.58f, 2.36f, 0.88f});
    return std::move(m.d);
}

void branch(M& m, Rng& rng, Vec3 a, Vec3 dir, float len, float r, int depth) {
    const Vec3 b = a + dir * len;
    m.tube(a, b, r, r * 0.62f, depth >= 2 ? 6 : 4, false);
    if (depth >= 3) return;
    const int n = depth == 0 ? 3 : 2;
    for (int i = 0; i < n; ++i) {
        const float ang = float(rng.range(0, 6.28));
        Vec3 d = normalize(dir + Vec3{std::cos(ang), float(rng.range(-0.2, 0.5)), std::sin(ang)} * 0.9f);
        branch(m, rng, a + dir * (len * float(rng.range(0.55, 1.0))), d, len * float(rng.range(0.5, 0.7)), r * 0.6f, depth + 1);
    }
}
MeshData deadTree(bool detailed) {
    M m;
    m.mat(C_PLANKS, CF_MESHUV, {0.32f, 0.3f, 0.28f});
    Rng rng(0xdeadu);
    if (detailed) branch(m, rng, {0, -0.2f, 0}, normalize(Vec3{0.08f, 1, 0.05f}), 4.5f, 0.28f, 0);
    else m.tube({0, -0.2f, 0}, {0.3f, 4.3f, 0.2f}, 0.28f, 0.1f, 5, false);
    return std::move(m.d);
}

MeshData slagHeap(int segs) {
    M m;
    m.mat(C_COBBLE, 0, {0.32f, 0.28f, 0.26f});
    const int rings = segs / 3;
    const uint32_t base = uint32_t(m.d.vertices.size());
    auto pt = [&](int i, int j) {
        const float t = float(i % segs) / float(segs) * 2 * PI, r = 1.0f - float(j) / float(rings);
        const float n = 1 + 0.18f * std::sin(t * 3 + 1.3f) + 0.1f * std::sin(t * 7 + float(j));
        const float h = 0.6f * std::pow(1 - r, 0.8f) * (1 + 0.15f * std::sin(t * 5));
        return Vec3{std::cos(t) * r * 1.3f * n, h, std::sin(t) * r * n};
    };
    for (int j = 0; j <= rings; ++j)
        for (int i = 0; i <= segs; ++i) m.v(pt(i, j), {0, 1, 0}, 0, 0);
    const uint32_t row = uint32_t(segs + 1);
    for (int j = 0; j < rings; ++j)
        for (int i = 0; i < segs; ++i) {
            const uint32_t a = base + uint32_t(j) * row + uint32_t(i);
            m.d.quad(a, a + row, a + row + 1, a + 1);
        }
    m.d.computeNormals();
    return std::move(m.d);
}

MeshData pipeBridge(bool detailed) {
    M m;
    const int s = detailed ? 12 : 6;
    m.mat(C_BRASS, 0, {0.85f, 0.8f, 0.75f});
    m.tube({-0.5f, 0, 0}, {0.5f, 0, 0}, 0.38f, 0.38f, s, false);
    m.mat(C_IRON);
    m.tube({-0.5f, 0.15f, 0.65f}, {0.5f, 0.15f, 0.65f}, 0.18f, 0.18f, s, false);
    m.box({-0.5f, -0.45f, -0.45f}, {0.5f, -0.38f, 0.9f}, 1 | 2);  // walkway grating under the pipes
    if (detailed) {
        for (float x = -0.4f; x <= 0.41f; x += 0.2f) m.tube({x - 0.004f, 0, 0}, {x + 0.004f, 0, 0}, 0.44f, 0.44f, s, true);  // flanges
        m.mat(C_BRASS);
        m.tube({0, 0.38f, 0}, {0, 0.6f, 0}, 0.05f, 0.05f, 6, false);
        m.tube({-0.01f, 0.62f, 0}, {0.01f, 0.62f, 0}, 0.25f, 0.25f, 10, true);  // valve wheel
    }
    return std::move(m.d);
}

MeshData waterTank(bool detailed) {
    M m;
    m.mat(C_IRON, CF_MESHUV);
    for (float x : {-1.1f, 1.1f})
        for (float z : {-1.1f, 1.1f}) m.tube({x, 0, z}, {x * 0.95f, 2.0f, z * 0.95f}, 0.08f, 0.07f, 6, false);
    m.mat(C_PLANKS, CF_MESHUV, {0.8f, 0.7f, 0.6f});
    m.tube({0, 2.0f, 0}, {0, 4.6f, 0}, 1.6f, 1.55f, detailed ? 16 : 8, true);
    m.mat(C_SLATE, CF_MESHUV);
    m.tube({0, 4.6f, 0}, {0, 5.6f, 0}, 1.75f, 0.1f, detailed ? 16 : 8, false);
    if (detailed) {
        m.mat(C_IRON, CF_MESHUV);
        for (float y : {2.4f, 3.3f, 4.2f}) m.tube({0, y, 0}, {0, y + 0.08f, 0}, 1.63f, 1.63f, 16, false);
    }
    return std::move(m.d);
}

MeshData factoryChimney(bool detailed) {
    M m;
    const int s = detailed ? 16 : 8;
    m.mat(C_BRICK, 0, {0.9f, 0.8f, 0.75f});
    m.tube({0, 0, 0}, {0, 1, 0}, 1.35f, 0.85f, s, false);
    m.mat(C_STONE, 0, {0.55f, 0.53f, 0.5f});
    m.tube({0, -0.01f, 0}, {0, 0.06f, 0}, 1.7f, 1.6f, s, true);
    m.mat(C_IRON);
    const float bands[] = {0.25f, 0.5f, 0.75f, 0.97f};
    for (float y : bands) {
        const float r = 1.35f + (0.85f - 1.35f) * y + 0.05f;
        m.tube({0, y - 0.006f, 0}, {0, y + 0.006f, 0}, r, r, s, false);
    }
    m.tube({0, 1.0f, 0}, {0, 1.02f, 0}, 1.0f, 1.0f, s, true);
    return std::move(m.d);
}

// ------------------------------------------------------------------ placement helpers

struct Frame {
    Vec3 o, X, Y{0, 1, 0}, Z;
};
Frame yawFrame(Vec3 o, float yaw) { return {o, {std::cos(yaw), 0, -std::sin(yaw)}, {0, 1, 0}, {std::sin(yaw), 0, std::cos(yaw)}}; }

struct Out {
    std::vector<std::vector<StaticInstance>> byPiece = std::vector<std::vector<StaticInstance>>(size_t(PIECE_COUNT));
    void add(Piece p, const Frame& f, Vec3 scale, float seed, uint32_t lit = 0, int layer = -1) {
        StaticInstance s;
        const Vec3 cols[3] = {f.X * scale.x, f.Y * scale.y, f.Z * scale.z};
        for (int r = 0; r < 3; ++r) {
            const float o = r == 0 ? f.o.x : r == 1 ? f.o.y : f.o.z;
            s.m[r * 4 + 0] = r == 0 ? cols[0].x : r == 1 ? cols[0].y : cols[0].z;
            s.m[r * 4 + 1] = r == 0 ? cols[1].x : r == 1 ? cols[1].y : cols[1].z;
            s.m[r * 4 + 2] = r == 0 ? cols[2].x : r == 1 ? cols[2].y : cols[2].z;
            s.m[r * 4 + 3] = o;
        }
        s.params[0] = float(int(p));
        s.params[1] = seed;
        s.params[2] = float(lit);
        s.params[3] = float(layer);
        byPiece[size_t(int(p))].push_back(s);
    }
    void box(Rect r, float y0, float h, int layer, float seed = 0) {
        const Vec2 c = r.center();
        add(Piece::Box, {{c.x, y0, c.y}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {r.width(), h, r.depth()}, seed, 0, layer);
    }
};

Piece bayPieceOf(Bay b) {
    switch (b) {
        case Bay::Window: return Piece::BayWindow;
        case Bay::WindowArch: return Piece::BayWindowArch;
        case Bay::WindowPair: return Piece::BayWindowPair;
        case Bay::Balcony: return Piece::BayBalcony;
        case Bay::Blank: return Piece::BayBlank;
        case Bay::Shop: return Piece::BayShop;
        case Bay::Door: return Piece::BayDoor;
        case Bay::Arch: return Piece::BayArch;
        case Bay::GroundWindow: return Piece::BayGroundWindow;
        case Bay::FactoryWindow: return Piece::BayFactoryWindow;
        case Bay::FactoryGate: return Piece::BayFactoryGate;
    }
    return Piece::BayBlank;
}

bool isOpenDoorway(const BuildingInterior& in, int side, int bay) {
    for (const InteriorDoor& d : in.doors)
        if (d.exterior && d.side == side && d.bay == bay) return true;
    return false;
}

std::vector<std::pair<float, float>> doorGaps(const CityPlan& plan, int index, const FacadeSide& f) {
    std::vector<std::pair<float, float>> gaps;
    if (!buildingIsHollow(plan, index)) return gaps;
    for (const InteriorDoor& d : plan.interiors[size_t(index)].doors) {
        if (!d.exterior || d.side != f.side) continue;
        const float centre = dot(d.pos - f.origin, f.along);
        gaps.push_back({centre - d.width / 2, centre + d.width / 2});
    }
    std::sort(gaps.begin(), gaps.end());
    return gaps;
}

Piece openDoorwayPiece(bool factory) { return factory ? Piece::BayFactoryGateOpen : Piece::BayDoorOpen; }

void placeBuilding(Out& out, const CityPlan& plan, int index) {
    const CityBuilding& b = plan.buildings[size_t(index)];
    const float Y = b.baseY;
    const float seed = rnd01(b.seed);
    const bool factory = b.kind == BuildingKind::Factory;
    const Rect body{b.r.x0 + BODY_INSET, b.r.z0 + BODY_INSET, b.r.x1 - BODY_INSET, b.r.z1 - BODY_INSET};
    const Rect found{b.r.x0 + 0.12f, b.r.z0 + 0.12f, b.r.x1 - 0.12f, b.r.z1 - 0.12f};
    out.box(found, Y - 4.5f, 4.5f, C_STONE, seed);
    const bool hollow = buildingIsHollow(plan, index);
    if (hollow) {
        for (const InteriorPlacement& p : interiorPlacements(plan, index)) out.add(p.piece, yawFrame(p.pos, p.yaw), p.scale, p.seed, 0, p.layer);
        for (const InteriorDoor& d : plan.interiors[size_t(index)].doors) {
            if (!d.exterior) continue;
            const float drop = Y - plan.groundAt(d.pos.x, d.pos.y);
            if (drop > 0.08f)
                out.add(Piece::EntryStoop, yawFrame({d.pos.x, Y + 0.01f, d.pos.y}, std::atan2(d.normal.x, d.normal.y)),
                        {d.width + 0.4f, drop + 0.35f, 1.45f}, seed);
        }
    } else {
        out.box(body, Y, b.height, C_BRICK, seed);
    }

    for (const FacadeSide& f : facadeSides(plan, index)) {
        const Frame side = yawFrame({f.origin.x, Y, f.origin.y}, f.yaw);
        auto at = [&](float along, float up, float out_) {
            Frame fr = side;
            fr.o = side.o + side.X * along + Vec3{0, up, 0} + side.Z * out_;
            return fr;
        };
        const int storeys = factory ? 1 : b.storeys;
        for (int s = 0; s < storeys; ++s) {
            const float y0 = storeyBase(s);
            const float h = factory ? b.height : (s == 0 ? CityPlan::GROUND_STOREY : CityPlan::STOREY);
            for (int j = 0; j < f.bays; ++j) {
                const Bay bay = bayKind(b, f, s, j);
                const Piece p = hollow && s == 0 && isOpenDoorway(plan.interiors[size_t(index)], f.side, j) ? openDoorwayPiece(factory) : bayPieceOf(bay);
                const float nominalW = factory ? FACTORY_BAY_W : BAY_W;
                const float nominalH = factory ? FACTORY_H : (s == 0 && p == Piece::BayBlank ? CityPlan::STOREY : h);
                const uint32_t lit = windowLit(b, f.side, s, j) ? 1u : 0u;
                const float bseed = rnd01(hash3(b.seed, f.side, s, j));
                out.add(p, at(float(j) * f.bayWidth, y0, 0), {f.bayWidth / nominalW, h / nominalH, 1}, bseed, lit);
                if (bay == Bay::Shop && (hash3(b.seed, f.side, j, 5) % 3u) == 0)
                    out.add(Piece::HangingSign, at(float(j) * f.bayWidth + 0.1f, 3.6f, 0.0f), {1, 1, 1}, bseed);
                if (!factory && s == 0 && f.street && b.storeys >= 3 && f.bays >= 3 && j > 0 && j < f.bays &&
                    (hash3(b.seed, f.side, j, 19) % 3u) == 0)
                    out.add(Piece::Banner, at(float(j) * f.bayWidth, 0.0f, 0.35f), {0.85f, 1.0f, 0.85f},
                            rnd01(hash3(b.seed, f.side, j, 23)));
            }
        }
        const bool open = f.covered <= 0.01f;
        if (!factory) {
            if (open) {
                float from = -0.1f;
                for (const auto& [gapStart, gapEnd] : doorGaps(plan, index, f)) {
                    if (gapStart - from > MIN_PLINTH_SEGMENT) out.add(Piece::Plinth, at(from, 0, 0), {gapStart - from, 1, 1}, seed);
                    from = gapEnd;
                }
                out.add(Piece::Plinth, at(from, 0, 0), {f.length + 0.1f - from, 1, 1}, seed);
            }
            out.add(Piece::Belt, at(-0.1f, CityPlan::GROUND_STOREY, 0), {f.length + 0.2f, 1, 1}, seed);
            out.add(Piece::Cornice, at(-0.5f, b.height - 0.62f, 0), {f.length + 1.0f, 1, 1}, seed);
            // a downpipe at a bay joint on street fronts
            if (f.street && f.bays >= 2) {
                const int jnt = 1 + int(hash2(b.seed, f.side, 31) % uint32_t(f.bays - 1));
                out.add(Piece::WallPipe, at(float(jnt) * f.bayWidth, 0, 0), {1, b.height - 0.7f, 1}, seed);
            }
        } else {
            out.add(Piece::Cornice, at(-0.3f, b.height - 0.62f, 0), {f.length + 0.6f, 1, 0.6f}, seed);
            if (f.side == 1 || f.side == 3) {
                if (f.length > 20) out.add(Piece::Catwalk, at(2.0f, 6.0f, 0.28f), {f.length - 4.0f, 1, 1}, seed);
            } else if (f.street || f.bays >= 3) {
                out.add(Piece::Gear, at(f.length / 2, b.height - 2.6f + 0.2f, 0.28f), {1.5f, 1.5f, 1.5f}, seed);
            }
        }
    }
    // roof rim on all four sides (also where a taller neighbour hides the facade below)
    for (int sd = 0; sd < 4; ++sd) {
        const Rect& r = b.r;
        Vec2 o;
        float yaw, len;
        switch (sd) {
            case 0: o = {r.x1, r.z0}, yaw = PI, len = r.width(); break;
            case 1: o = {r.x1, r.z1}, yaw = PI / 2, len = r.depth(); break;
            case 2: o = {r.x0, r.z1}, yaw = 0, len = r.width(); break;
            default: o = {r.x0, r.z0}, yaw = -PI / 2, len = r.depth(); break;
        }
        const Frame side = yawFrame({o.x, Y + b.height, o.y}, yaw);
        auto at = [&](float along) {
            Frame fr = side;
            fr.o = side.o + side.X * along;
            return fr;
        };
        if (b.roof == RoofKind::Flat || b.roof == RoofKind::Dome) out.add(Piece::Parapet, at(0), {len, 1, 1}, seed);
        if (b.roof == RoofKind::Mansard) {
            out.add(Piece::MansardSide, at(MANSARD_IN), {std::max(0.01f, len - 2 * MANSARD_IN), 1, 1}, seed);
            out.add(Piece::MansardCorner, at(0), {1, 1, 1}, seed);
            if ((b.street >> sd) & 1) {
                const int bays = std::max(1, int(std::lround(len / BAY_W)));
                const float bw = len / float(bays);
                for (int j = 0; j < bays; ++j) {
                    const float x = (float(j) + 0.5f) * bw;
                    if (x < MANSARD_IN + 0.8f || x > len - MANSARD_IN - 0.8f) continue;
                    out.add(Piece::Dormer, at(x), {1, 1, 1}, seed, windowLit(b, sd, b.storeys, j) ? 1u : 0u);
                }
            }
        }
    }
    const Vec2 c = b.r.center();
    const float top = Y + b.height;
    switch (b.roof) {
        case RoofKind::Flat:
        case RoofKind::Dome: {
            out.add(Piece::RoofCap, {{c.x, top + 0.02f, c.y}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {b.r.width(), 1, b.r.depth()}, seed);
            if (b.roof == RoofKind::Dome) {
                const float R = std::min(b.r.width(), b.r.depth()) * 0.33f;
                out.add(Piece::DomeDrum, {{c.x, top, c.y}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {R, 3.4f, R}, seed);
                out.add(Piece::Dome, {{c.x, top + 3.4f, c.y}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {R * 1.04f, R * 1.04f, R * 1.04f}, seed, 1);
                out.add(Piece::AetherCrown, yawFrame({c.x, top + 3.4f + R * 1.15f, c.y}, rnd01(hash2(b.seed, 9, 13)) * PI),
                        {R, R, R}, seed, 1);
            }
            break;
        }
        case RoofKind::Mansard:
            out.add(Piece::RoofCap, {{c.x, top + MANSARD_UP, c.y}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
                    {b.r.width() - 2 * MANSARD_IN, 1, b.r.depth() - 2 * MANSARD_IN}, seed);
            break;
        case RoofKind::Gable: {
            const float rise = roofRise(b);
            if (b.ridgeAlongX)
                out.add(Piece::GableRoof, {{b.r.x0, top, c.y}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {b.r.width(), rise, b.r.depth()}, seed);
            else
                out.add(Piece::GableRoof, {{c.x, top, b.r.z1}, {0, 0, -1}, {0, 1, 0}, {1, 0, 0}}, {b.r.depth(), rise, b.r.width()}, seed);
            break;
        }
        case RoofKind::Sawtooth: {
            const float rise = roofRise(b);
            const bool alongX = b.r.width() >= b.r.depth();  // teeth march along the long axis
            const float span = alongX ? b.r.width() : b.r.depth();
            const int n = std::max(1, int(std::lround(span / 6.0f)));
            const float tw = span / float(n);
            for (int i = 0; i < n; ++i) {
                if (alongX)  // local z -> +x (tooth width), local x -> -z (length)
                    out.add(Piece::SawTooth, {{b.r.x0 + float(i) * tw, top, b.r.z1}, {0, 0, -1}, {0, 1, 0}, {1, 0, 0}},
                            {b.r.depth(), rise, tw}, seed);
                else
                    out.add(Piece::SawTooth, {{b.r.x0, top, b.r.z0 + float(i) * tw}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
                            {b.r.width(), rise, tw}, seed);
            }
            break;
        }
    }
    for (const Vec3& t : buildingChimneys(plan, b)) out.add(Piece::ChimneyStack, yawFrame(t, b.ridgeAlongX ? 0.0f : PI / 2), {1, 1, 1}, seed);

    // ---- CONCEPT: gothic skyline (hand-modelled pieces)
    // corner turrets: corbelled out above the ground storey, one storey higher than the eaves, cone roof
    for (int cnr = 0; cnr < 4; ++cnr) {
        if (!((b.turrets >> cnr) & 1)) continue;
        const Vec2 corner = cnr == 0 ? Vec2{b.r.x1, b.r.z0} : cnr == 1 ? Vec2{b.r.x1, b.r.z1} : cnr == 2 ? Vec2{b.r.x0, b.r.z1} : Vec2{b.r.x0, b.r.z0};
        const Vec2 dir = normalize(corner - c);
        const Vec2 at = corner - dir * (TURRET_R * 0.45f);  // half buried in the corner
        const float yaw = std::atan2(dir.x, dir.y) - PI / 4;  // windows (faces 1, 3, 5) towards the corner
        const float R = TURRET_R;
        out.add(Piece::TurretCorbel, yawFrame({at.x, Y + storeyBase(1), at.y}, yaw), {R, R, R}, seed);
        for (int st = 1; st <= b.storeys; ++st)
            out.add(Piece::TurretStorey, yawFrame({at.x, Y + storeyBase(st), at.y}, yaw), {R, 1, R}, seed, windowLit(b, 4 + cnr, st, 0) ? 1u : 0u);
        out.add(Piece::TurretRoof, yawFrame({at.x, Y + storeyBase(b.storeys + 1), at.y}, yaw), {R, R, R}, seed);
    }
    if (b.tower > 0) {  // clock tower rising from the middle of the roof, clock faces on every side, spire on top
        const float W = towerWidth(b);
        const int n = std::max(1, int(std::lround(b.tower / CityPlan::STOREY)));
        for (int k = 0; k < n; ++k)
            out.add(Piece::TowerStorey, yawFrame({c.x, top + CityPlan::STOREY * float(k), c.y}, 0), {W, 1, W}, seed, (hash2(b.seed, k, 77) & 1u));
        const float cy = top + CityPlan::STOREY * (float(n) - 0.5f);
        for (int sd = 0; sd < 4 && b.clock; ++sd) {
            const float yaw = float(sd) * PI / 2;
            const Frame f = yawFrame({c.x + std::sin(yaw) * (W * 0.5f + 0.06f), cy, c.y + std::cos(yaw) * (W * 0.5f + 0.06f)}, yaw);
            out.add(Piece::ClockFace, f, Vec3{1, 1, 1} * (W * 0.34f), seed, 1);
        }
        out.add(Piece::Spire, yawFrame({c.x, top + CityPlan::STOREY * float(n), c.y}, 0), Vec3{1, 1, 1} * W, seed);
    } else if (b.spire) {
        const float W = spireWidth(b);
        const float base = b.roof == RoofKind::Mansard ? top + MANSARD_UP : b.roof == RoofKind::Gable ? top + roofRise(b) * 0.8f : top + 0.5f;
        out.add(Piece::Spire, yawFrame({c.x, base, c.y}, b.ridgeAlongX ? 0.0f : PI / 2), Vec3{1, 1, 1} * W, seed);
    }
}

}  // namespace

std::vector<KitPiece> buildCityKit() {
    std::vector<KitPiece> k(static_cast<size_t>(PIECE_COUNT));
    auto set = [&](Piece p, KitPiece v) { k[size_t(int(p))] = std::move(v); };
    set(Piece::Box, single(unitBox(C_BRICK)));
    {
        M m;
        m.mat(C_SLATE);
        m.quad({-0.5f, 0, -0.5f}, {0.5f, 0, -0.5f}, {0.5f, 0, 0.5f}, {-0.5f, 0, 0.5f}, {0, 1, 0});
        set(Piece::RoofCap, single(std::move(m.d), false));
    }
    set(Piece::Plinth, twoLod(strip(0, true), strip(0, true), 1e9f, 300, false));
    set(Piece::Belt, twoLod(strip(1, true), strip(1, true), 1e9f, 500, false));
    set(Piece::Cornice, twoLod(strip(2, true), strip(2, false), 90, 1500, true));
    set(Piece::Parapet, single(strip(3, true)));
    set(Piece::GableRoof, single(gableRoof()));
    set(Piece::MansardSide, single(mansardSide()));
    set(Piece::MansardCorner, single(mansardCorner()));
    set(Piece::Dormer, dormer());
    set(Piece::SawTooth, single(sawTooth()));
    set(Piece::DomeDrum, twoLod(domeDrum(24), domeDrum(12), 120, 1500));
    set(Piece::Dome, twoLod(domeTop(24, 10), domeTop(12, 5), 120, 1500));
    set(Piece::ChimneyStack, twoLod(chimneyStack(), chimneyStack(), 1e9f, 700));
    set(Piece::WallPipe, twoLod(wallPipe(8), wallPipe(4), 50, 220, false));
    set(Piece::HangingSign, prop(hangingSign(), hangingSign(), 1e9f, 120));
    set(Piece::Gear, twoLod(gearPiece(true), gearPiece(false), 60, 500));
    set(Piece::Catwalk, twoLod(catwalk(), catwalk(), 1e9f, 300));
    set(Piece::BayWindow, windowBay(0));
    set(Piece::BayWindowArch, windowBay(1));
    set(Piece::BayWindowPair, windowBay(2));
    set(Piece::BayBalcony, balconyBay());
    set(Piece::BayBlank, blankBay(CityPlan::STOREY));
    set(Piece::BayGroundWindow, groundWindowBay());
    set(Piece::BayShop, shopBay());
    set(Piece::BayDoor, doorBay());
    set(Piece::BayArch, archBay());
    set(Piece::BayFactoryWindow, factoryBay(false));
    set(Piece::BayFactoryGate, factoryBay(true));
    set(Piece::BayDoorOpen, doorBayOpen());
    set(Piece::BayFactoryGateOpen, factoryBay(true, true));
    set(Piece::Cobbles, single(cobbles(), false));
    set(Piece::Rails, single(rails(), false, 250));
    set(Piece::GateTower, twoLod(gateTower(true), gateTower(false), 120, 2000));
    set(Piece::GasLamp, prop(gasLamp(0), gasLamp(1), 35, 320));
    set(Piece::SteamVent, prop(steamVent(), steamVent(), 1e9f, 90));
    k[size_t(int(Piece::SteamVent))].castsShadow = false;
    set(Piece::Bench, prop(bench(true), bench(false), 30, 120));
    set(Piece::MarketStall, prop(marketStall(true), marketStall(false), 40, 250));
    set(Piece::Bollard, prop(bollard(), bollard(), 1e9f, 100));
    set(Piece::Crates, prop(crates(), crates(), 1e9f, 150));
    set(Piece::Monument, twoLod(monument(true), monument(false), 80, 1200));
    set(Piece::TramStop, prop(tramStop(), tramStop(), 1e9f, 250));
    set(Piece::GuardPost, prop(guardPost(), guardPost(), 1e9f, 300));
    set(Piece::DeadTree, prop(deadTree(true), deadTree(false), 60, 500));
    set(Piece::SlagHeap, twoLod(slagHeap(24), slagHeap(12), 120, 1500));
    set(Piece::PipeBridge, twoLod(pipeBridge(true), pipeBridge(false), 60, 600));
    set(Piece::WaterTank, twoLod(waterTank(true), waterTank(false), 80, 900));
    set(Piece::FactoryChimney, twoLod(factoryChimney(true), factoryChimney(false), 150, 2500));
    addModelledPieces(k);
    addInteriorPieces(k);
    set(Piece::SidewalkSlab, single(sidewalkSlab(), false));
    set(Piece::TerraceRail, prop(terraceRail(), terraceRail(), 1e9f, 200));
    set(Piece::EntryStoop, single(entryStoop()));
    return k;
}

std::vector<StaticInstance> cityInstances(const CityPlan& plan) {
    Out out;

    {
        const Rect& r = plan.inner;
        const int nx = std::max(1, int(std::ceil(r.width() / 40.0f)));
        const int nz = std::max(1, int(std::ceil(r.depth() / 40.0f)));
        const float pw = r.width() / float(nx), pd = r.depth() / float(nz);
        for (int j = 0; j < nz; ++j)
            for (int i = 0; i < nx; ++i) {
                const float cx = r.x0 + (float(i) + 0.5f) * pw, cz = r.z0 + (float(j) + 0.5f) * pd;
                out.add(Piece::Cobbles, {{cx, plan.groundAt(cx, cz), cz}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {pw, 1, pd}, 0);
            }
    }
    auto sidewalkAt = [&](float x, float z) {
        for (const CityStreet& s : plan.streets)
            if (s.r.contains(x, z)) return s.sidewalk;
        return 0.0f;
    };
    for (const CityBlock& bl : plan.blocks) {
        const Vec2 c = bl.r.center();
        Rect s = bl.r;
        s.x0 -= sidewalkAt(bl.r.x0 - 0.5f, c.y);
        s.x1 += sidewalkAt(bl.r.x1 + 0.5f, c.y);
        s.z0 -= sidewalkAt(c.x, bl.r.z0 - 0.5f);
        s.z1 += sidewalkAt(c.x, bl.r.z1 + 0.5f);
        const int layer = bl.kind == BlockKind::Plaza ? C_COBBLE : C_STONE;
        out.add(Piece::SidewalkSlab, {{c.x, plan.groundAt(c.x, c.y), c.y}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
                {s.width(), CityPlan::SIDEWALK_Y, s.depth()}, bl.kind == BlockKind::Plaza ? 0.5f : 0.0f, 0, layer);
    }
    for (const CityStreet& s : plan.streets) {
        if (!s.tram) continue;
        const Vec2 c = s.r.center();
        const float len = s.alongX ? s.r.width() : s.r.depth();
        const int segs = std::max(1, int(std::ceil(len / 40.0f)));
        const float sl = len / float(segs);
        for (int k = 0; k < segs; ++k) {
            const float t0 = float(k) * sl;
            const float mx = s.alongX ? s.r.x0 + t0 + sl * 0.5f : c.x;
            const float mz = s.alongX ? c.y : s.r.z0 + t0 + sl * 0.5f;
            const float ry = plan.groundAt(mx, mz);
            for (float off : {-2.2f, 2.2f}) {
                if (s.alongX) out.add(Piece::Rails, {{s.r.x0 + t0, ry, c.y + off}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {sl, 1, 1}, 0);
                else out.add(Piece::Rails, {{c.x + off, ry, s.r.z1 - t0}, {0, 0, -1}, {0, 1, 0}, {1, 0, 0}}, {sl, 1, 1}, 0);
            }
        }
    }
    for (size_t si = 0; si < plan.streets.size(); ++si) {
        const CityStreet& s = plan.streets[si];
        if (s.sidewalk <= 0.0f) continue;
        const float len = s.alongX ? s.r.width() : s.r.depth();
        const float a0 = s.alongX ? s.r.x0 : s.r.z0;
        const float c = s.alongX ? s.r.center().y : s.r.center().x;
        const float hw = (s.alongX ? s.r.depth() : s.r.width()) * 0.5f;
        auto world = [&](float along, float across) { return s.alongX ? Vec2{a0 + along, c + across} : Vec2{c + across, a0 + along}; };
        for (int side : {-1, 1}) {
            const float across = float(side) * (hw - s.sidewalk + 0.25f);
            for (float t = 12.0f; t < len - 12.0f; t += 6.0f) {
                const Vec2 q = world(t, across);
                const Vec2 b = world(t - 2.0f, across), f = world(t + 2.0f, across);
                if (std::abs(plan.groundAt(f.x, f.y) - plan.groundAt(b.x, b.y)) * 0.25f < 0.048f) continue;
                if (plan.blocked(q.x, q.y, 1.5f) || plan.plaza.contains(q.x, q.y, -1.5f)) continue;
                bool cross = false;
                for (const CityStreet& o : plan.streets)
                    if (&o != &s && o.alongX != s.alongX && o.r.contains(q.x, q.y, -1.0f)) cross = true;
                if (cross) continue;
                const float yaw = s.alongX ? (side < 0 ? 0.0f : PI) : (side < 0 ? PI * 0.5f : -PI * 0.5f);
                out.add(Piece::TerraceRail, yawFrame({q.x, plan.groundAt(q.x, q.y), q.y}, yaw), {1, 1, 1}, 0.0f);
            }
        }
    }

    for (int i = 0; i < int(plan.buildings.size()); ++i) placeBuilding(out, plan, i);

    for (const Rect& w : plan.walls) {
        const bool alongX = w.width() >= w.depth();
        const float len = alongX ? w.width() : w.depth();
        const int segs = std::max(1, int(std::ceil(len / 16.0f)));
        for (int k = 0; k < segs; ++k) {
            const float u0 = float(k) / float(segs), u1 = float(k + 1) / float(segs);
            const Rect seg = alongX ? Rect{w.x0 + u0 * len, w.z0, w.x0 + u1 * len, w.z1}
                                    : Rect{w.x0, w.z0 + u0 * len, w.x1, w.z0 + u1 * len};
            const Vec2 sc = seg.center();
            const float sy = plan.groundAt(sc.x, sc.y);
            out.box(seg, sy - 4.5f, CityPlan::WALL_HEIGHT + 4.5f, C_STONE, 0.3f);
            const Rect cap{seg.x0 - (k == 0 || alongX ? 0.2f : 0.0f), seg.z0 - (k == 0 || !alongX ? 0.2f : 0.0f),
                           seg.x1 + (k + 1 == segs || alongX ? 0.2f : 0.0f), seg.z1 + (k + 1 == segs || !alongX ? 0.2f : 0.0f)};
            out.box(cap, sy + CityPlan::WALL_HEIGHT, 0.45f, C_STONE, 0.7f);
        }
    }
    for (const CityGate& g : plan.gates) {
        const Vec2 fwd{std::sin(g.yaw), std::cos(g.yaw)}, right{std::cos(g.yaw), -std::sin(g.yaw)};
        for (float s : {-1.0f, 1.0f}) {
            const Vec2 p = g.pos + right * (s * (g.width / 2 + 2.4f));
            out.add(Piece::GateTower, yawFrame({p.x, plan.groundAt(p.x, p.y), p.y}, g.yaw), {1, 1, 1}, 0.5f);
        }
        (void)fwd;
        const float gy = plan.groundAt(g.pos.x, g.pos.y);
        const float hw = g.width / 2 + 0.5f;
        const Vec2 a = g.pos - right * hw, b2 = g.pos + right * hw;
        const Rect bridge{std::min(a.x, b2.x) - std::abs(fwd.x) * 1.6f, std::min(a.y, b2.y) - std::abs(fwd.y) * 1.6f,
                          std::max(a.x, b2.x) + std::abs(fwd.x) * 1.6f, std::max(a.y, b2.y) + std::abs(fwd.y) * 1.6f};
        out.box(bridge, gy + 7.6f, 2.2f, C_STONE, 0.4f);
    }

    for (const CityBridge& br : plan.bridges) {  // CONCEPT: covered skybridges, 3 m segments
        const Vec3 d = br.b - br.a;
        const float len = length(d);
        const int n = std::max(1, int(std::lround(len / 3.0f)));
        const Vec3 X = d / len;
        const Frame f{br.a, X, {0, 1, 0}, cross(X, Vec3{0, 1, 0})};  // right-handed: local +z = X x up
        for (int k = 0; k < n; ++k) {
            Frame fk = f;
            fk.o = br.a + X * (len * float(k) / float(n));
            out.add(Piece::BridgeSegment, fk, {len / float(n) / 3.0f, 1, 1}, rnd01(hash2(uint32_t(k), int(br.a.x), int(br.a.z))), 1);
        }
    }
    for (const CityAirship& a : plan.airships) out.add(Piece::Airship, yawFrame(a.pos, a.yaw), {1, 1, 1}, rnd01(a.seed), 1);

    for (size_t si = 0; si < plan.streets.size(); ++si) {
        const CityStreet& s = plan.streets[si];
        if (s.kind != StreetKind::Avenue) continue;
        const Vec2 sc = s.r.center();
        const float seed = rnd01(hash2(plan.seed, int(si), 91));
        if (s.alongX) {
            const float span = s.r.depth();
            for (float ax : {plan.plaza.x0, plan.plaza.x1}) {
                if (ax > plan.inner.x0 + 8.0f && ax < plan.inner.x1 - 8.0f)
                    out.add(Piece::StreetArch, yawFrame({ax, plan.groundAt(ax, sc.y), sc.y}, PI * 0.5f), {span, 1.0f, 1.0f}, seed, 1);
            }
        } else {
            const float span = s.r.width();
            for (float az : {plan.plaza.z0, plan.plaza.z1}) {
                if (az > plan.inner.z0 + 8.0f && az < plan.inner.z1 - 8.0f)
                    out.add(Piece::StreetArch, yawFrame({sc.x, plan.groundAt(sc.x, az), az}, 0.0f), {span, 1.0f, 1.0f}, seed, 1);
            }
        }
    }

    for (const CityProp& p : plan.props) {
        const Frame f = yawFrame(p.pos, p.yaw);
        const float seed = rnd01(p.seed);
        switch (p.kind) {
            case CityPropKind::GasLamp: out.add(Piece::GasLamp, f, {1, 1, 1}, seed, 1); break;
            case CityPropKind::SteamVent: out.add(Piece::SteamVent, f, {1, 1, 1}, seed); break;
            case CityPropKind::Bench: out.add(Piece::Bench, f, {1, 1, 1}, seed); break;
            case CityPropKind::MarketStall: out.add(Piece::MarketStall, f, {1, 1, 1}, seed, 1); break;
            case CityPropKind::Bollard: out.add(Piece::Bollard, f, {1, 1, 1}, seed); break;
            case CityPropKind::Crates: out.add(Piece::Crates, f, {1, 1, 1}, seed); break;
            case CityPropKind::Monument: out.add(Piece::Monument, f, {1, 1, 1}, seed, 1); break;
            case CityPropKind::TramStop: out.add(Piece::TramStop, f, {1, 1, 1}, seed); break;
            case CityPropKind::GuardPost: out.add(Piece::GuardPost, f, {1, 1, 1}, seed, 1); break;
            case CityPropKind::DeadTree: out.add(Piece::DeadTree, f, {p.scale, p.scale, p.scale}, seed); break;
            case CityPropKind::SlagHeap: out.add(Piece::SlagHeap, f, {p.scale, p.scale, p.scale}, seed); break;
            case CityPropKind::PipeBridge: out.add(Piece::PipeBridge, f, {p.scale, 1, 1}, seed); break;
            case CityPropKind::WaterTank: out.add(Piece::WaterTank, f, {1, 1, 1}, seed); break;
            case CityPropKind::Chimney: out.add(Piece::FactoryChimney, f, {1, p.scale, 1}, seed); break;
            case CityPropKind::HeroStatue: out.add(Piece::HeroStatue, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::AetherOrrery: out.add(Piece::AetherOrrery, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::HarborShip: out.add(Piece::HarborShip, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::HarborCrane: out.add(Piece::HarborCrane, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::PierDeck: out.add(Piece::PierDeck, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::Banner: out.add(Piece::Banner, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::Windmill: out.add(Piece::Windmill, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::ElevatorPavilion: out.add(Piece::ElevatorPavilion, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::GrandCathedral: out.add(Piece::GrandCathedral, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::StoneViaduct: out.add(Piece::StoneViaduct, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::TriumphalArch: out.add(Piece::TriumphalArch, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::FoundryReactor: out.add(Piece::FoundryReactor, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::ObservatoryDome: out.add(Piece::ObservatoryDome, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::ClockCitadel: out.add(Piece::ClockCitadel, f, {p.scale, p.scale, p.scale}, seed, 1); break;
            case CityPropKind::DrydockGantry: out.add(Piece::DrydockGantry, f, {p.scale, p.scale, p.scale}, seed, 1); break;
        }
    }

    std::vector<StaticInstance> all;
    for (const auto& v : out.byPiece) all.insert(all.end(), v.begin(), v.end());
    return all;
}

}  // namespace game
