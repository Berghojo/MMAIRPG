// Hand-modelled gothic / steampunk pieces of the city kit (hard-surface kit, engine/render/hardsurface.hpp), after
// the skyline of docs/concept: corner turrets, slate spires with lucarnes, clock towers, covered skybridges and
// airships. Each piece is assembled from closed parts per city material layer; LOD 1 is the same model reduced by
// quadric edge collapses. Textures are projected from world space by CITY_FS (no CF_MESHUV), so pieces can be
// scaled without stretching bricks.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>

#include "engine/render/glb_loader.hpp"
#include "engine/render/hardsurface.hpp"
#include "engine/render/simplify.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/buildings.hpp"
#include "game/content/materials.hpp"

namespace game {

using mm::Mat4;
using mm::MeshData;
using mm::PI;
using mm::Quat;
using mm::Vec2;
using mm::Vec3;
namespace hs = mm::hs;

namespace {

/** A piece under construction: one soup per (layer, flags). */
struct Parts {
    struct Part {
        int layer;
        uint8_t flags;
        Vec3 rgb{1, 1, 1};
        hs::Soup soup;
    };
    std::vector<Part> parts;
    hs::Soup& at(int layer, uint8_t flags = 0, Vec3 rgb = {1, 1, 1}) {
        for (Part& p : parts)
            if (p.layer == layer && p.flags == flags && std::abs(p.rgb.x - rgb.x) < 1e-3f && std::abs(p.rgb.y - rgb.y) < 1e-3f &&
                std::abs(p.rgb.z - rgb.z) < 1e-3f)
                return p.soup;
        parts.push_back({layer, flags, rgb, {}});
        return parts.back().soup;
    }
    MeshData mesh(float maxError = 0) const {
        MeshData out;
        auto byte = [](float x) { return uint8_t(std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f)); };
        for (const Part& p : parts) {
            hs::Soup s = p.soup;
            if (s.idx.empty()) continue;
            if (maxError > 0) hs::simplify(s, maxError);
            MeshData m = hs::toMesh(s, 40.0f);
            for (mm::MeshVertex& v : m.vertices) {
                v.layer = uint8_t(p.layer);
                v.flags = p.flags;
                v.r = byte(p.rgb.x);
                v.g = byte(p.rgb.y);
                v.b = byte(p.rgb.z);
                v.a = 255;
                v.ao = 255;
            }
            out.append(m, Mat4{});
        }
        return out;
    }
};

Mat4 T(float x, float y, float z) { return Mat4::translate({x, y, z}); }
Mat4 rotY(float a) { return Mat4::rotate(Quat::axisAngle({0, 1, 0}, a)); }
Mat4 rotX(float a) { return Mat4::rotate(Quat::axisAngle({1, 0, 0}, a)); }
Mat4 rotZ(float a) { return Mat4::rotate(Quat::axisAngle({0, 0, 1}, a)); }

KitPiece kit(const Parts& p, float lodErr, float lod1, float maxDist, bool shadow = true) {
    KitPiece k;
    k.lod[0] = p.mesh();
    k.lod[1] = p.mesh(lodErr);
    k.lodDistance[0] = lod1;
    k.lodDistance[1] = 1e9f;
    k.maxDistance = maxDist;
    k.castsShadow = shadow;
    return k;
}

/** Small gabled dormer window (lucarne) facing +z, base centre at the origin, width w. */
void lucarne(Parts& m, const Mat4& at, float w) {
    const float h = w * 1.25f, d = w * 0.9f;
    m.at(C_STONE).append(hs::box({0, h * 0.5f, -d * 0.5f}, {w * 0.5f, h * 0.5f, d * 0.5f}, w * 0.03f), at);
    m.at(C_GLASS, CF_GLASS).append(hs::box({0, h * 0.5f, 0.0f}, {w * 0.3f, h * 0.38f, 0.02f}, 0), at);
    const std::vector<Vec2> gable{{-w * 0.62f, 0}, {w * 0.62f, 0}, {0, w * 0.6f}};
    m.at(C_SLATE).append(hs::extrude(gable, d * 0.55f, w * 0.02f), at * T(0, h, -d * 0.45f));
}

/** Brass finial: a rod with two balls and a spike. */
void finial(Parts& m, const Mat4& at, float s) {
    m.at(C_BRASS).append(hs::lathe({{0, 0}, {0.05f * s, 0}, {0.04f * s, 0.25f * s}, {0.11f * s, 0.32f * s}, {0.11f * s, 0.4f * s},
                                    {0.03f * s, 0.48f * s}, {0.03f * s, 0.8f * s}, {0.07f * s, 0.86f * s}, {0.07f * s, 0.92f * s},
                                    {0.012f * s, 0.98f * s}, {0, 1.35f * s}},
                                   8),
                         at);
}

// ------------------------------------------------------------------------------------------------ turret

/** One storey of an octagonal corner turret: radius 1 (scaled), 3.5 m high, brick with a stone band and two
 * windows facing out (+x, +z quadrant faces; the turret sits on a corner, the other faces are buried). */
Parts turretStorey() {
    Parts m;
    m.at(C_BRICK).append(hs::lathe({{1.0f, 0}, {1.0f, 3.5f}}, 8, PI / 8, PI / 8 + 2 * PI));
    m.at(C_STONE).append(hs::lathe({{0.98f, 3.18f}, {1.07f, 3.22f}, {1.07f, 3.45f}, {0.98f, 3.5f}}, 8, PI / 8, PI / 8 + 2 * PI));
    for (int k = 0; k < 8; ++k) {
        const float a = float(k) * PI / 4;  // face centres (the octagon's flats)
        const Mat4 face = rotY(a) * T(0, 0, 0.924f);
        if (k == 1 || k == 3 || k == 5) {
            m.at(C_STONE).append(hs::box({0, 1.75f, 0.03f}, {0.3f, 0.95f, 0.04f}, 0.012f), face);   // frame
            m.at(C_GLASS, CF_GLASS).append(hs::box({0, 1.75f, 0.05f}, {0.22f, 0.86f, 0.02f}, 0), face);
            m.at(C_STONE).append(hs::box({0, 0.74f, 0.08f}, {0.34f, 0.05f, 0.08f}, 0.01f), face);  // sill
        }
    }
    return m;
}

/** Corbel under the turret (stepped stone cone), radius 1 at the top, hangs 1.6 below the origin. */
Parts turretCorbel() {
    Parts m;
    m.at(C_STONE).append(hs::lathe({{0, -1.7f}, {0.12f, -1.7f}, {0.3f, -1.4f}, {0.42f, -1.4f}, {0.62f, -0.9f}, {0.72f, -0.9f}, {0.92f, -0.3f},
                                    {1.04f, -0.3f}, {1.04f, 0}, {0, 0}},
                                   8, PI / 8, PI / 8 + 2 * PI));
    return m;
}

/** Bell-flared octagonal cone roof (radius 1), with a lucarne and a finial. */
Parts turretRoof() {
    Parts m;
    m.at(C_SLATE).append(hs::lathe({{0, 0}, {1.16f, 0}, {1.12f, 0.12f}, {0.88f, 0.55f}, {0.5f, 1.4f}, {0.2f, 2.3f}, {0.04f, 2.85f}, {0, 2.9f}}, 8,
                                   PI / 8, PI / 8 + 2 * PI));
    m.at(C_IRON).append(hs::lathe({{0, -0.06f}, {1.2f, -0.06f}, {1.2f, 0.04f}, {0, 0.04f}}, 8, PI / 8, PI / 8 + 2 * PI));  // gutter ring
    lucarne(m, rotY(PI / 4) * T(0, 0.35f, 0.72f), 0.42f);
    finial(m, T(0, 2.85f, 0), 1.0f);
    return m;
}

// ------------------------------------------------------------------------------------------------ spire

/** Slate spire over a roof: square stone gallery (width 1), octagonal drum, needle spire with ribs and four
 * lucarnes, brass finial with a weather vane. Scaled uniformly by the building's spire width; ~4.4 units tall. */
Parts spire() {
    Parts m;
    // gallery: a stone platform with a pierced parapet
    m.at(C_STONE).append(hs::box({0, 0.04f, 0}, {0.52f, 0.04f, 0.52f}, 0.01f));
    for (int s = 0; s < 4; ++s) {
        const Mat4 side = rotY(float(s) * PI / 2);
        m.at(C_STONE).append(hs::box({0, 0.16f, 0.49f}, {0.52f, 0.02f, 0.03f}, 0.005f), side);
        for (int k = 0; k < 7; ++k) m.at(C_STONE).append(hs::box({-0.45f + 0.15f * float(k), 0.12f, 0.49f}, {0.018f, 0.06f, 0.02f}, 0), side);
    }
    // octagonal drum with tall louvred openings
    m.at(C_BRICK).append(hs::lathe({{0.38f, 0.08f}, {0.38f, 0.9f}}, 8, PI / 8, PI / 8 + 2 * PI));
    m.at(C_STONE).append(hs::lathe({{0.37f, 0.86f}, {0.43f, 0.88f}, {0.43f, 0.95f}, {0, 0.95f}}, 8, PI / 8, PI / 8 + 2 * PI));
    for (int k = 0; k < 8; ++k) {
        const Mat4 face = rotY(float(k) * PI / 4) * T(0, 0, 0.351f);
        m.at(C_IRON).append(hs::box({0, 0.48f, 0.0f}, {0.08f, 0.26f, 0.012f}, 0), face);
        const std::vector<Vec2> arch{{-0.1f, 0}, {0.1f, 0}, {0.1f, 0.08f}, {0.07f, 0.14f}, {0, 0.17f}, {-0.07f, 0.14f}, {-0.1f, 0.08f}};
        m.at(C_STONE).append(hs::extrude(arch, 0.02f, 0.004f), face * T(0, 0.74f, 0.01f));
    }
    // needle
    m.at(C_SLATE).append(hs::lathe({{0, 0.94f}, {0.44f, 0.94f}, {0.4f, 1.05f}, {0.3f, 1.6f}, {0.17f, 2.6f}, {0.06f, 3.6f}, {0.015f, 4.1f}, {0, 4.12f}}, 8,
                                   PI / 8, PI / 8 + 2 * PI));
    for (int k = 0; k < 8; ++k) {  // iron ribs on the hips of the needle
        const float a = PI / 8 + float(k) * PI / 4, c = std::sin(a), s = std::cos(a);
        std::vector<Vec3> rib;
        const float rr[5] = {0.44f, 0.3f, 0.17f, 0.06f, 0.015f}, yy[5] = {0.98f, 1.6f, 2.6f, 3.6f, 4.1f};
        for (int i = 0; i < 5; ++i) rib.push_back({c * (rr[i] + 0.006f), yy[i], s * (rr[i] + 0.006f)});
        m.at(C_IRON).append(hs::sweep(hs::circle(0.012f, 4), rib));
    }
    for (int s = 0; s < 4; ++s) lucarne(m, rotY(float(s) * PI / 2) * T(0, 1.32f, 0.26f), 0.16f);
    finial(m, T(0, 4.05f, 0), 0.6f);
    // weather vane: an arrow on the finial
    const std::vector<Vec2> vane{{-0.25f, -0.02f}, {0.12f, -0.02f}, {0.12f, -0.06f}, {0.25f, 0}, {0.12f, 0.06f}, {0.12f, 0.02f}, {-0.25f, 0.02f},
                                {-0.3f, 0.07f}, {-0.3f, -0.07f}};
    m.at(C_BRASS).append(hs::extrude(vane, 0.006f, 0), T(0, 4.6f, 0));
    return m;
}

// ------------------------------------------------------------------------------------------------ clock tower

/** One storey of a square tower shaft (width 1, scaled), 3.5 m: stone corner pilasters, brick panels, a lancet
 * window per side under a pointed arch, a cornice band. */
Parts towerStorey() {
    Parts m;
    m.at(C_BRICK).append(hs::box({0, 1.75f, 0}, {0.47f, 1.75f, 0.47f}, 0));
    for (int c = 0; c < 4; ++c) {
        const Mat4 r = rotY(float(c) * PI / 2);
        m.at(C_STONE).append(hs::box({0.46f, 1.75f, 0.46f}, {0.06f, 1.75f, 0.06f}, 0.008f), r);   // pilaster
        m.at(C_STONE).append(hs::box({0, 3.4f, 0.48f}, {0.54f, 0.08f, 0.035f}, 0.01f), r);         // band
        const std::vector<Vec2> lancet{{-0.11f, 0}, {0.11f, 0}, {0.11f, 1.2f}, {0.06f, 1.42f}, {0, 1.52f}, {-0.06f, 1.42f}, {-0.11f, 1.2f}};
        std::vector<Vec2> frame = lancet;
        for (Vec2& p : frame) p = {p.x * 1.45f, p.y * 1.06f - 0.05f};
        m.at(C_STONE).append(hs::extrude(frame, 0.025f, 0.005f), r * T(0, 0.9f, 0.47f));
        m.at(C_GLASS, CF_GLASS).append(hs::extrude(lancet, 0.012f, 0), r * T(0, 0.9f, 0.49f));
    }
    return m;
}

/** Clock face (radius 1, facing +z): brass bezel, a dial lit from dusk (CF_LAMP), hour marks, hands, and a
 * quarter of a great gear showing behind it. */
Parts clockFace() {
    Parts m;
    std::vector<Vec3> ring;
    for (int k = 0; k < 32; ++k) ring.push_back({std::cos(float(k) * PI / 16), std::sin(float(k) * PI / 16), 0.06f});
    m.at(C_BRASS).append(hs::sweep(hs::circle(0.06f, 6), ring, true, {0, 0, 1}));
    m.at(C_STONE, CF_LAMP).append(hs::cylinder(0.95f, -0.02f, 0.04f, 32, 0.01f), rotX(PI / 2));
    for (int h = 0; h < 12; ++h) {
        const float a = float(h) * PI / 6;
        const float len = h % 3 == 0 ? 0.16f : 0.09f;
        m.at(C_IRON).append(hs::box({0, 0.8f - len * 0.5f, 0.06f}, {h % 3 == 0 ? 0.035f : 0.02f, len * 0.5f, 0.015f}, 0), rotZ(a));
    }
    m.at(C_IRON).append(hs::box({0, 0.25f, 0.09f}, {0.035f, 0.28f, 0.012f}, 0.004f), rotZ(-0.9f));  // hour hand
    m.at(C_IRON).append(hs::box({0, 0.36f, 0.11f}, {0.022f, 0.4f, 0.012f}, 0.004f), rotZ(2.2f));    // minute hand
    m.at(C_BRASS).append(hs::cylinder(0.07f, 0.05f, 0.14f, 12, 0.01f), rotX(PI / 2));
    m.at(C_BRASS).append(hs::extrude(hs::gearOutline(18, 1.12f, 1.28f), {hs::circle(0.9f, 24)}, {0.05f}, 0.01f), T(0, 0, -0.02f));
    return m;
}

// ------------------------------------------------------------------------------------------------ skybridge

/** A 3 m segment of a covered iron-and-glass bridge between buildings (along +x, centred on z, floor top at y = 0):
 * an arched stone soffit below, riveted iron frames with glazing, a slate saddle roof. */
Parts bridgeSegment() {
    Parts m;
    const float W = 1.6f, H = 2.9f;
    m.at(C_STONE).append(hs::box({1.5f, -0.25f, 0}, {1.5f, 0.25f, W + 0.15f}, 0.03f));
    // arched soffit under the deck (a shallow vault across the bridge)
    const std::vector<Vec2> vault{{-W - 0.15f, 0}, {W + 0.15f, 0}, {W + 0.15f, -0.25f}, {W * 0.6f, -0.55f}, {0, -0.65f}, {-W * 0.6f, -0.55f},
                                  {-W - 0.15f, -0.25f}};
    m.at(C_BRICK).append(hs::extrude(vault, 1.5f, 0.02f), T(1.5f, -0.25f, 0) * rotY(PI / 2));
    for (float sz : {-1.0f, 1.0f}) {
        for (float x : {0.0f, 3.0f}) m.at(C_IRON).append(hs::box({x, H * 0.5f, sz * W}, {0.07f, H * 0.5f, 0.07f}, 0.01f));  // posts
        m.at(C_IRON).append(hs::box({1.5f, H, sz * W}, {1.55f, 0.07f, 0.08f}, 0.01f));        // top rail
        m.at(C_IRON).append(hs::box({1.5f, 0.55f, sz * W}, {1.55f, 0.06f, 0.07f}, 0.01f));    // sill rail
        m.at(C_GLASS, CF_GLASS).append(hs::box({1.5f, (H + 0.6f) * 0.5f, sz * W}, {1.45f, (H - 0.6f) * 0.5f, 0.015f}, 0));
        m.at(C_IRON).append(hs::sweep(hs::circle(0.025f, 4), {{0.05f, 0.6f, sz * (W + 0.02f)}, {2.95f, H - 0.05f, sz * (W + 0.02f)}}));  // brace
        m.at(C_BRASS).append(hs::box({1.5f, 0.3f, sz * (W + 0.02f)}, {1.5f, 0.2f, 0.03f}, 0.01f));  // kick plate
    }
    const std::vector<Vec2> roof{{-W - 0.35f, 0}, {W + 0.35f, 0}, {0, 1.1f}};
    m.at(C_SLATE).append(hs::extrude(roof, 1.52f, 0.02f), T(1.5f, H + 0.05f, 0) * rotY(PI / 2));
    return m;
}

// ------------------------------------------------------------------------------------------------ airship

/** A cargo airship (~46 m along +x): ribbed canvas envelope (painted, CF_TINT), tail fins, a gondola with lit windows
 * on struts, two engine pods with four-bladed propellers. */
Parts airship() {
    Parts m;
    std::vector<Vec2> env;
    const int N = 22;
    for (int i = 0; i <= N; ++i) {  // radius along the length (y of the lathe), blunt nose, long tapering tail
        const float t = float(i) / float(N), x = -23.0f + 46.0f * t;
        const float r = 7.0f * std::pow(std::sin(PI * std::pow(t, 0.72f)), 0.75f);
        env.push_back({std::max(r, 0.0f), x});
    }
    env.front().x = 0, env.back().x = 0;
    const Mat4 alongX = rotZ(-PI / 2);  // lathe +y -> +x
    m.at(C_STONE, CF_TINT).append(hs::lathe(env, 20), alongX);
    for (int k = 0; k < 9; ++k) {  // hoops
        const float t = 0.12f + 0.09f * float(k), x = -23.0f + 46.0f * t;
        const float r = 7.0f * std::pow(std::sin(PI * std::pow(t, 0.72f)), 0.75f) + 0.05f;
        std::vector<Vec3> hoop;
        for (int j = 0; j < 20; ++j) hoop.push_back({x, r * std::cos(float(j) * PI / 10), r * std::sin(float(j) * PI / 10)});
        m.at(C_BRASS).append(hs::sweep(hs::circle(0.12f, 5), hoop, true, {1, 0, 0}));
    }
    // tail fins (cross)
    const std::vector<Vec2> fin{{0, 0}, {6.5f, 0}, {8.0f, 4.2f}, {3.5f, 4.6f}};
    for (int k = 0; k < 4; ++k) m.at(C_PLANKS).append(hs::extrude(fin, 0.12f, 0.03f), rotX(float(k) * PI / 2) * T(13.5f, 2.2f, 0));
    // gondola on struts under the envelope
    m.at(C_PLANKS).append(hs::box({1.0f, -8.6f, 0}, {6.0f, 1.2f, 1.7f}, 0.15f));
    m.at(C_IRON).append(hs::box({1.0f, -7.3f, 0}, {6.2f, 0.12f, 1.85f}, 0.04f));
    for (int k = 0; k < 7; ++k)
        for (float sz : {-1.0f, 1.0f}) m.at(C_GLASS, CF_LAMP).append(hs::box({-3.6f + 1.25f * float(k), -8.5f, sz * 1.71f}, {0.4f, 0.35f, 0.03f}, 0));
    for (float x : {-4.0f, 1.0f, 6.0f})
        for (float sz : {-1.0f, 1.0f}) m.at(C_IRON).append(hs::sweep(hs::circle(0.09f, 4), {{x, -7.4f, sz * 1.5f}, {x * 0.95f, -5.4f, sz * 2.6f}}));
    // engine pods on outriggers
    for (float sz : {-1.0f, 1.0f}) {
        const Vec3 pod{-2.0f, -7.0f, sz * 5.0f};
        m.at(C_IRON).append(hs::sweep(hs::circle(0.12f, 4), {{-2.0f, -7.6f, sz * 1.6f}, pod}));
        m.at(C_BRASS).append(hs::lathe({{0, -1.6f}, {0.5f, -1.4f}, {0.7f, -0.6f}, {0.7f, 0.8f}, {0.45f, 1.5f}, {0, 1.6f}}, 10), T(pod.x, pod.y, pod.z) * alongX);
        for (int b = 0; b < 4; ++b) {
            const std::vector<Vec2> blade{{0.1f, -0.15f}, {2.0f, -0.25f}, {2.2f, 0}, {2.0f, 0.25f}, {0.1f, 0.15f}};
            m.at(C_PLANKS).append(hs::extrude(blade, 0.05f, 0.01f), T(pod.x - 1.75f, pod.y, pod.z) * rotY(PI / 2) * rotZ(float(b) * PI / 2 + 0.3f));
        }
    }
    return m;
}

Parts aetherCrown() {
    Parts m;
    m.at(C_STONE).append(hs::lathe({{0, 0}, {0.58f, 0}, {0.62f, 0.12f}, {0.52f, 0.24f}, {0.46f, 0.34f}, {0, 0.34f}}, 8, PI / 8, PI / 8 + 2 * PI));
    m.at(C_BRASS).append(hs::lathe({{0.50f, 0.32f}, {0.56f, 0.36f}, {0.56f, 0.44f}, {0.48f, 0.48f}}, 12));
    for (int k = 0; k < 4; ++k) {
        const Mat4 r = rotY(float(k) * PI * 0.5f + PI * 0.25f);
        m.at(C_STONE).append(hs::box({0, 0.52f, 0.46f}, {0.07f, 0.36f, 0.09f}, 0.01f), r);
        m.at(C_BRASS).append(hs::lathe({{0, 0.86f}, {0.09f, 0.88f}, {0.06f, 1.18f}, {0.02f, 1.48f}, {0, 1.58f}}, 6), r * T(0, 0, 0.46f));
        m.at(C_IRON).append(hs::sweep(hs::circle(0.028f, 5), {{0, 0.36f, 0.44f}, {0, 0.82f, 0.28f}, {0, 1.05f, 0.14f}}), r);
    }
    const Mat4 center = T(0, 1.15f, 0);
    m.at(C_BRASS).append(hs::extrude(hs::gearOutline(24, 0.82f, 0.94f), {hs::circle(0.68f, 24)}, {0.08f}, 0.015f), center * rotX(0.32f) * rotY(0.28f));
    m.at(C_BRASS).append(hs::extrude(hs::gearOutline(18, 0.58f, 0.68f), {hs::circle(0.47f, 20)}, {0.07f}, 0.015f), center * rotY(PI * 0.5f + 0.22f) * rotX(-0.42f));
    std::vector<Vec3> eqRing;
    for (int i = 0; i < 24; ++i) {
        const float a = float(i) * 2.0f * PI / 24.0f;
        eqRing.push_back({std::cos(a) * 0.72f, 0.0f, std::sin(a) * 0.72f});
    }
    m.at(C_IRON).append(hs::sweep(hs::circle(0.032f, 5), eqRing, true, {0, 1, 0}), center * rotZ(0.18f));
    m.at(C_GLASS, CF_LAMP).append(hs::lathe({{0, -0.26f}, {0.16f, -0.14f}, {0.22f, 0.0f}, {0.16f, 0.14f}, {0, 0.26f}}, 10), center);
    m.at(C_BRASS).append(hs::lathe({{0, 1.42f}, {0.08f, 1.48f}, {0.04f, 1.88f}, {0.09f, 1.96f}, {0.03f, 2.04f}, {0, 2.55f}}, 8));
    return m;
}

Parts streetArch() {
    Parts m;
    const float halfSpan = 0.50f;
    const float deckY = 10.6f;
    const float crownY = 12.6f;
    for (float sx : {-1.0f, 1.0f}) {
        const float px = sx * (halfSpan - 0.025f);
        m.at(C_STONE).append(hs::box({px, 5.2f, 0}, {0.035f, 5.2f, 0.62f}, 0.01f));
        m.at(C_STONE).append(hs::box({px, 0.55f, 0}, {0.048f, 0.55f, 0.78f}, 0.012f));
        m.at(C_STONE).append(hs::box({px, deckY + 0.35f, 0}, {0.052f, 0.45f, 0.82f}, 0.012f));
        m.at(C_BRASS).append(hs::box({px, deckY + 1.05f, 0}, {0.038f, 0.32f, 0.58f}, 0.01f));
        m.at(C_IRON).append(hs::lathe({{0, deckY + 1.35f}, {0.028f, deckY + 1.42f}, {0.018f, deckY + 2.35f}, {0, deckY + 2.85f}}, 6), T(px, 0, 0));
    }
    const int segs = 16;
    std::vector<Vec3> lowerChord, upperChord;
    lowerChord.reserve(size_t(segs + 1));
    upperChord.reserve(size_t(segs + 1));
    for (int i = 0; i <= segs; ++i) {
        const float u = -1.0f + 2.0f * float(i) / float(segs);
        const float x = u * (halfSpan - 0.025f);
        const float arch = std::sqrt(std::max(0.0f, 1.0f - u * u));
        lowerChord.push_back({x, deckY + (crownY - deckY) * arch, 0});
        upperChord.push_back({x, deckY + 1.05f + 1.45f * arch, 0});
    }
    for (float sz : {-0.38f, 0.38f}) {
        m.at(C_IRON).append(hs::sweep(hs::circle(0.11f, 6), lowerChord), T(0, 0, sz));
        m.at(C_IRON).append(hs::sweep(hs::circle(0.09f, 6), upperChord), T(0, 0, sz));
        for (int i = 1; i < segs; ++i) {
            const float midY = 0.5f * (lowerChord[size_t(i)].y + upperChord[size_t(i)].y);
            const float halfH = 0.5f * (upperChord[size_t(i)].y - lowerChord[size_t(i)].y);
            m.at(C_IRON).append(hs::box({lowerChord[size_t(i)].x, midY, sz}, {0.005f, halfH, 0.06f}, 0.002f));
        }
    }
    for (int i = 2; i < segs; i += 2) {
        m.at(C_IRON).append(hs::box({upperChord[size_t(i)].x, upperChord[size_t(i)].y, 0}, {0.005f, 0.055f, 0.38f}, 0.002f));
    }
    m.at(C_BRASS).append(hs::extrude(hs::gearOutline(16, 0.052f, 0.064f), {hs::circle(0.032f, 16)}, {0.42f}, 0.004f),
                         T(0, crownY + 0.55f, 0) * Mat4::scale({1.0f, 18.0f, 1.0f}));
    m.at(C_IRON).append(hs::box({0, crownY - 0.58f, 0}, {0.003f, 0.58f, 0.04f}, 0.001f));
    m.at(C_GLASS, CF_LAMP).append(hs::lathe({{0, 0}, {0.022f, 0.15f}, {0.026f, 0.45f}, {0.016f, 0.68f}, {0, 0.72f}}, 8),
                                  T(0, crownY - 1.75f, 0));
    m.at(C_BRASS).append(hs::lathe({{0, 0.65f}, {0.032f, 0.68f}, {0.012f, 0.92f}, {0, 0.98f}}, 8), T(0, crownY - 1.75f, 0));
    return m;
}

Parts heroStatue() {
    Parts m;
    const Vec3 ivory{0.96f, 0.93f, 0.88f};
    const Vec3 bronze{0.85f, 0.72f, 0.42f};
    m.at(C_STONE, 0, ivory).append(hs::lathe({{0, 0}, {3.2f, 0}, {3.2f, 0.45f}, {2.7f, 0.52f}, {2.7f, 0.95f}, {2.2f, 1.05f}, {2.2f, 1.45f}, {0, 1.45f}}, 8,
                                              PI / 8, PI / 8 + 2 * PI));
    m.at(C_STONE, 0, ivory).append(hs::lathe({{1.45f, 1.45f}, {1.38f, 3.65f}, {1.62f, 3.82f}, {1.62f, 4.15f}, {0, 4.15f}}, 8, PI / 8, PI / 8 + 2 * PI));
    m.at(C_BRASS, 0, bronze).append(hs::lathe({{1.48f, 1.55f}, {1.56f, 1.75f}, {1.48f, 1.95f}, {1.42f, 3.35f}, {1.56f, 3.52f}, {1.44f, 3.65f}}, 8,
                                              PI / 8, PI / 8 + 2 * PI));
    for (int k = 0; k < 4; ++k) {
        const Mat4 r = rotY(float(k) * PI * 0.5f);
        m.at(C_BRASS, 0, bronze).append(hs::box({0, 2.55f, 1.42f}, {0.42f, 0.56f, 0.08f}, 0.015f), r);
    }
    const Mat4 fig = T(0, 4.15f, 0);
    m.at(C_BRASS, 0, bronze).append(hs::lathe({{0, 0}, {0.65f, 0}, {0.58f, 0.28f}, {0, 0.28f}}, 12), fig);
    for (float sx : {-0.26f, 0.26f}) {
        m.at(C_BRASS, 0, bronze).append(hs::lathe({{0.0f, 0.28f}, {0.20f, 0.28f}, {0.17f, 1.1f}, {0.21f, 1.85f}, {0.0f, 1.95f}}, 10),
                                        fig * T(sx, 0, 0.05f));
    }
    m.at(C_BRASS, 0, bronze).append(hs::lathe({{0, 1.85f}, {0.44f, 1.85f}, {0.36f, 2.45f}, {0.54f, 3.05f}, {0.22f, 3.22f}, {0, 3.25f}}, 12), fig);
    m.at(C_BRASS, 0, bronze).append(hs::lathe({{0, 3.28f}, {0.19f, 3.35f}, {0.24f, 3.62f}, {0.20f, 3.88f}, {0, 4.02f}}, 12), fig);
    m.at(C_STONE, 0, {0.45f, 0.12f, 0.12f}).append(hs::box({0, 1.75f, -0.42f}, {0.62f, 1.35f, 0.08f}, 0.02f), fig * rotX(0.14f));
    m.at(C_BRASS, 0, bronze).append(hs::box({-0.68f, 2.68f, 0.12f}, {0.18f, 0.42f, 0.16f}, 0.03f), fig * rotZ(-0.22f));
    m.at(C_BRASS, 0, bronze).append(hs::box({0.68f, 2.68f, 0.12f}, {0.18f, 0.42f, 0.16f}, 0.03f), fig * rotZ(0.22f));
    m.at(C_BRASS, 0, bronze).append(hs::lathe({{0, 0.3f}, {0.06f, 0.3f}, {0.05f, 4.35f}, {0.14f, 4.48f}, {0.0f, 5.25f}}, 8),
                                    fig * T(0.78f, 0, 0.32f) * rotX(-0.08f));
    const std::vector<Vec2> shield{{-0.48f, -0.62f}, {0.48f, -0.62f}, {0.48f, 0.18f}, {0.0f, 0.72f}, {-0.48f, 0.18f}};
    m.at(C_BRASS, 0, bronze).append(hs::extrude(shield, 0.08f, 0.02f), fig * T(-0.78f, 2.0f, 0.38f) * rotY(-0.55f) * rotX(PI));
    return m;
}

Parts aetherOrrery() {
    Parts m;
    const Vec3 marble{0.94f, 0.94f, 0.96f};
    m.at(C_STONE, 0, marble).append(hs::lathe({{0, 0}, {3.8f, 0}, {3.8f, 0.48f}, {3.1f, 0.56f}, {3.1f, 1.05f}, {2.4f, 1.15f}, {2.4f, 1.65f},
                                               {1.7f, 1.75f}, {1.65f, 2.75f}, {2.0f, 2.95f}, {0, 2.95f}},
                                              12));
    for (int k = 0; k < 4; ++k) {
        const Mat4 r = rotY(float(k) * PI * 0.5f + PI * 0.25f);
        m.at(C_BRASS).append(hs::sweep(hs::circle(0.14f, 6), {{2.0f, 2.8f, 0}, {2.35f, 4.5f, 0}, {1.45f, 6.2f, 0}, {0.35f, 6.9f, 0}}), r);
        m.at(C_STONE, 0, marble).append(hs::box({2.75f, 1.8f, 0}, {0.32f, 1.1f, 0.32f}, 0.04f), r);
        m.at(C_BRASS).append(hs::lathe({{0, 2.9f}, {0.28f, 3.0f}, {0.14f, 4.2f}, {0.26f, 4.35f}, {0.08f, 5.1f}, {0, 5.5f}}, 8),
                             r * T(2.75f, 0, 0));
    }
    const Mat4 c = T(0, 6.6f, 0);
    m.at(C_BRASS).append(hs::extrude(hs::gearOutline(32, 3.25f, 3.62f), {hs::circle(2.85f, 32)}, {0.26f}, 0.03f), c * rotX(0.35f) * rotY(0.2f));
    m.at(C_BRASS).append(hs::extrude(hs::gearOutline(24, 2.45f, 2.76f), {hs::circle(2.10f, 28)}, {0.22f}, 0.03f), c * rotY(1.1f) * rotX(-0.55f));
    m.at(C_BRASS).append(hs::extrude(hs::gearOutline(18, 1.75f, 2.00f), {hs::circle(1.48f, 24)}, {0.18f}, 0.02f), c * rotZ(0.85f) * rotX(0.45f));
    m.at(C_GLASS, CF_LAMP, {0.32f, 0.85f, 1.0f}).append(hs::lathe({{0, -1.05f}, {0.72f, -0.78f}, {1.05f, 0.0f}, {0.72f, 0.78f}, {0, 1.05f}}, 16), c);
    m.at(C_BRASS).append(hs::lathe({{0, 3.3f}, {0.32f, 3.45f}, {0.12f, 4.5f}, {0.24f, 4.65f}, {0.06f, 5.5f}, {0, 6.1f}}, 10), T(0, 6.6f, 0));
    return m;
}

Parts harborShip() {
    Parts m;
    const Vec3 hull{0.34f, 0.24f, 0.17f};
    const Vec3 deck{0.58f, 0.45f, 0.30f};
    const Vec3 sail{0.92f, 0.86f, 0.72f};
    std::vector<Vec2> profile{{-11.5f, 0.0f}, {-8.5f, 2.4f}, {-3.0f, 3.3f}, {4.5f, 3.2f}, {9.8f, 2.1f}, {12.8f, 0.0f},
                              {9.8f, -2.1f}, {4.5f, -3.2f}, {-3.0f, -3.3f}, {-8.5f, -2.4f}};
    m.at(C_PLANKS, 0, hull).append(hs::extrude(profile, 1.55f, 0.12f), rotX(-PI / 2) * T(0, 0, -1.35f));
    m.at(C_PLANKS, 0, deck).append(hs::extrude(profile, 0.25f, 0.05f), rotX(-PI / 2) * T(0, 0, 1.72f) * Mat4::scale({0.95f, 0.95f, 1.0f}));
    m.at(C_PLANKS, 0, hull).append(hs::box({-7.8f, 2.85f, 0}, {2.9f, 0.95f, 2.35f}, 0.08f));
    m.at(C_PLANKS, 0, hull).append(hs::box({8.0f, 2.55f, 0}, {2.2f, 0.65f, 1.95f}, 0.08f));
    for (int k = 0; k < 4; ++k) {
        const float kx = -9.6f + float(k) * 1.25f;
        for (float sz : {-2.38f, 2.38f}) m.at(C_GLASS, CF_LAMP).append(hs::box({kx, 2.85f, sz}, {0.26f, 0.24f, 0.04f}, 0));
    }
    m.at(C_IRON).append(hs::lathe({{0, 0}, {0.95f, 0}, {0.82f, 6.2f}, {0.98f, 6.45f}, {0.98f, 6.85f}, {0, 6.85f}}, 12), T(-1.8f, 1.95f, 0));
    m.at(C_BRASS).append(hs::lathe({{0.88f, 4.6f}, {0.96f, 4.6f}, {0.94f, 5.1f}, {0.86f, 5.1f}}, 12), T(-1.8f, 1.95f, 0));
    for (int i = 0; i < 2; ++i) {
        const float mx = i == 0 ? 4.4f : -4.8f;
        const float mh = i == 0 ? 15.5f : 12.8f;
        m.at(C_PLANKS, 0, deck).append(hs::lathe({{0.34f, 1.9f}, {0.26f, mh * 0.55f}, {0.14f, mh}, {0, mh + 0.3f}}, 8), T(mx, 0, 0));
        for (int tier = 0; tier < 2; ++tier) {
            const float y = tier == 0 ? 6.8f : 11.4f;
            const float hw = (tier == 0 ? 4.6f : 3.4f) * (i == 0 ? 1.0f : 0.85f);
            const float sh = tier == 0 ? 3.8f : 2.9f;
            m.at(C_PLANKS, 0, hull).append(hs::box({mx, y, 0}, {0.12f, 0.12f, hw}, 0.02f));
            m.at(C_STONE, CF_TINT, sail).append(hs::plate(
                [&](float u, float v, Vec3& p, Vec3& n) {
                    const float z = (u - 0.5f) * 2.0f * hw * 0.92f;
                    const float py = y - 0.15f - v * sh;
                    const float billow = std::sin(PI * v) * std::cos(0.95f * (u - 0.5f)) * 1.1f;
                    p = {mx + billow + 0.18f, py, z};
                    n = normalize(Vec3{1.0f, 0.1f, 0.0f});
                },
                8, 6, 0.08f));
        }
    }
    m.at(C_PLANKS, 0, hull).append(hs::sweep(hs::circle(0.18f, 6), {{10.2f, 2.8f, 0}, {16.2f, 4.8f, 0}}));
    return m;
}

Parts harborCrane() {
    Parts m;
    m.at(C_STONE).append(hs::box({0, 0.45f, 0}, {2.4f, 0.45f, 2.4f}, 0.06f));
    for (float sx : {-1.4f, 1.4f})
        for (float sz : {-1.4f, 1.4f}) m.at(C_IRON).append(hs::sweep(hs::circle(0.18f, 6), {{sx, 0.9f, sz}, {sx * 0.65f, 6.2f, sz * 0.65f}}));
    m.at(C_IRON).append(hs::box({0, 6.45f, 0}, {1.6f, 0.32f, 1.6f}, 0.04f));
    m.at(C_IRON).append(hs::box({-0.3f, 7.8f, 0}, {1.5f, 1.15f, 1.25f}, 0.05f));
    m.at(C_BRASS).append(hs::extrude(hs::gearOutline(16, 0.95f, 1.12f), {hs::circle(0.55f, 14)}, {0.16f}, 0.02f), T(-0.2f, 7.9f, 1.32f));
    m.at(C_IRON).append(hs::sweep(hs::circle(0.15f, 6), {{0.5f, 7.6f, 0}, {5.2f, 11.4f, 0}, {9.4f, 14.2f, 0}}));
    m.at(C_IRON).append(hs::sweep(hs::circle(0.10f, 6), {{-1.2f, 8.8f, 0}, {9.4f, 14.2f, 0}}));
    m.at(C_IRON).append(hs::sweep(hs::circle(0.06f, 5), {{9.4f, 14.2f, 0}, {9.4f, 7.2f, 0}}));
    m.at(C_BRASS).append(hs::lathe({{0, 6.6f}, {0.32f, 6.85f}, {0.24f, 7.25f}, {0, 7.25f}}, 8), T(9.4f, 0, 0));
    m.at(C_PLANKS).append(hs::box({9.4f, 5.5f, 0}, {0.9f, 0.9f, 0.9f}, 0.05f));
    return m;
}

Parts pierDeck() {
    Parts m;
    const Vec3 timber{0.44f, 0.34f, 0.24f};
    m.at(C_PLANKS, 0, timber).append(hs::box({0, -0.22f, 9.0f}, {4.2f, 0.22f, 9.0f}, 0.04f));
    for (float x : {-3.6f, 0.0f, 3.6f})
        for (float z : {1.5f, 6.5f, 11.5f, 16.5f}) {
            m.at(C_PLANKS, 0, timber * 0.72f).append(hs::lathe({{0.26f, -5.8f}, {0.26f, 0.85f}, {0, 0.92f}}, 8), T(x, 0, z));
            if (x != 0.0f) m.at(C_IRON).append(hs::lathe({{0.18f, 0}, {0.14f, 0.38f}, {0.24f, 0.46f}, {0, 0.50f}}, 8), T(x, 0, z));
        }
    m.at(C_IRON).append(hs::lathe({{0.14f, 0}, {0.09f, 3.1f}, {0, 3.1f}}, 6), T(0, 0, 17.0f));
    m.at(C_GLASS, CF_LAMP).append(hs::box({0, 3.25f, 17.0f}, {0.22f, 0.26f, 0.22f}, 0.02f));
    return m;
}

Parts banner() {
    Parts m;
    const Vec3 pole{0.24f, 0.22f, 0.20f};
    const Vec3 crimson{0.62f, 0.08f, 0.09f};
    m.at(C_IRON, 0, pole).append(hs::lathe({{0.16f, 0}, {0.14f, 0.35f}, {0.06f, 0.42f}, {0.045f, 4.9f}, {0, 4.9f}}, 8));
    m.at(C_BRASS).append(hs::lathe({{0, 4.85f}, {0.09f, 4.95f}, {0.02f, 5.25f}, {0, 5.42f}}, 8));
    m.at(C_IRON, 0, pole).append(hs::box({0, 4.55f, 0.36f}, {0.04f, 0.04f, 0.45f}, 0.01f));
    m.at(C_STONE, 0, crimson).append(hs::plate(
        [&](float u, float v, Vec3& p, Vec3& n) {
            const float z = 0.08f + u * 0.68f;
            const float y = 4.52f - v * 2.55f + (v > 0.78f ? -0.35f * (1.0f - std::abs(2.0f * u - 1.0f)) : 0.0f);
            const float x = 0.05f * std::sin(v * 6.0f + u * 2.0f);
            p = {x, y, z};
            n = {1, 0, 0};
        },
        4, 8, 0.03f));
    m.at(C_BRASS).append(hs::box({0, 4.52f, 0.42f}, {0.04f, 0.06f, 0.36f}, 0.008f));
    return m;
}

Parts windmill() {
    Parts m;
    const Vec3 wall{0.82f, 0.77f, 0.68f};
    m.at(C_STONE, 0, wall).append(hs::lathe({{0, 0}, {3.6f, 0}, {3.6f, 1.4f}, {3.2f, 1.6f}, {2.4f, 9.6f}, {2.2f, 11.4f}, {0, 11.4f}}, 12));
    m.at(C_SLATE).append(hs::lathe({{0, 11.3f}, {2.65f, 11.3f}, {2.45f, 12.1f}, {1.6f, 13.8f}, {0.4f, 14.9f}, {0, 15.2f}}, 12));
    finial(m, T(0, 15.1f, 0), 1.4f);
    m.at(C_IRON).append(hs::lathe({{0.34f, 0}, {0.28f, 2.9f}, {0, 2.9f}}, 8), T(0, 11.7f, 1.8f) * rotX(PI / 2));
    for (int k = 0; k < 4; ++k) {
        const Mat4 arm = T(0, 11.7f, 4.2f) * rotZ(float(k) * PI * 0.5f + 0.35f);
        m.at(C_PLANKS).append(hs::box({0, 3.6f, 0}, {0.14f, 3.8f, 0.14f}, 0.02f), arm);
        m.at(C_STONE, 0, {0.94f, 0.90f, 0.80f}).append(hs::box({0.75f, 4.1f, 0.05f}, {0.65f, 3.0f, 0.03f}, 0.01f), arm * rotY(0.18f));
        for (int r = 0; r < 5; ++r)
            m.at(C_PLANKS).append(hs::box({0.72f, 1.6f + float(r) * 1.25f, 0}, {0.72f, 0.06f, 0.08f}, 0.01f), arm);
    }
    return m;
}

Parts elevatorPavilion() {
    Parts m;
    const Vec3 bronze{0.92f, 0.76f, 0.42f};
    const Vec3 iron{0.24f, 0.24f, 0.26f};
    const Vec3 stone{0.82f, 0.80f, 0.76f};
    m.at(C_STONE, 0, stone).append(hs::box({0, 0.12f, 0}, {2.45f, 0.12f, 2.45f}, 0.02f));
    for (float sx : {-1.95f, 1.95f})
        for (float sz : {-1.95f, 1.95f}) {
            m.at(C_STONE, 0, stone).append(hs::box({sx, 0.58f, sz}, {0.34f, 0.48f, 0.34f}, 0.02f));
            m.at(C_IRON, 0, iron).append(hs::lathe({{0.22f, 1.05f}, {0.18f, 1.45f}, {0.16f, 7.25f}, {0.24f, 7.65f}}, 8), T(sx, 0, sz));
            m.at(C_BRASS, 0, bronze).append(hs::lathe({{0.23f, 1.45f}, {0.26f, 1.62f}, {0.23f, 7.25f}, {0.28f, 7.55f}}, 8), T(sx, 0, sz));
        }
    m.at(C_IRON, 0, iron).append(hs::box({0, 7.82f, 0}, {2.35f, 0.22f, 2.35f}, 0.03f));
    m.at(C_BRASS, 0, bronze).append(hs::box({0, 8.12f, 0}, {2.52f, 0.14f, 2.52f}, 0.03f));
    m.at(C_SLATE).append(hs::lathe({{0, 8.22f}, {3.15f, 8.22f}, {2.6f, 9.15f}, {1.2f, 9.95f}, {0, 10.25f}}, 4, PI / 4, PI / 4 + 2 * PI));
    for (int sd = 0; sd < 4; ++sd) {
        const Mat4 r = rotY(float(sd) * PI * 0.5f);
        m.at(C_BRASS, 0, bronze).append(hs::box({0, 7.52f, 2.02f}, {1.95f, 0.16f, 0.12f}, 0.02f), r);
        const std::vector<Vec2> arch{{-1.55f, 0}, {-1.25f, 0}, {-1.15f, 0.52f}, {-0.65f, 0.92f}, {0, 1.05f}, {0.65f, 0.92f},
                                     {1.15f, 0.52f}, {1.25f, 0}, {1.55f, 0}, {1.55f, 1.25f}, {-1.55f, 1.25f}};
        m.at(C_IRON, 0, iron).append(hs::extrude(arch, 0.10f, 0.015f), r * T(0, 6.25f, 1.96f));
    }
    for (float sx : {-0.55f, 0.55f}) {
        m.at(C_BRASS, 0, bronze).append(hs::extrude(hs::gearOutline(16, 1.05f, 1.18f), {hs::circle(0.75f, 16)}, {0.14f}, 0.02f),
                                        T(sx, 10.55f, 0) * rotY(PI * 0.5f));
        m.at(C_IRON, 0, iron).append(hs::box({sx, 9.9f, 0}, {0.10f, 0.75f, 0.14f}, 0.01f));
    }
    finial(m, T(0, 10.25f, 0), 1.4f);
    m.at(C_GLASS, CF_LAMP).append(hs::box({0, 5.75f, 2.18f}, {0.26f, 0.34f, 0.26f}, 0.02f));
    m.at(C_BRASS, 0, bronze).append(hs::box({0, 6.18f, 2.18f}, {0.34f, 0.08f, 0.34f}, 0.02f));
    m.at(C_IRON, 0, iron).append(hs::lathe({{0.26f, 0}, {0.22f, 9.4f}, {0.30f, 9.6f}, {0, 9.6f}}, 8), T(-2.35f, 0, -2.15f));
    return m;
}

std::string lowerAscii(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::pair<int, uint8_t> cityMaterialOfName(const std::string& rawName) {
    const std::string n = lowerAscii(rawName);
    if (n.find("lamp") != std::string::npos || n.find("glow") != std::string::npos || n.find("ember") != std::string::npos)
        return {C_GLASS, CF_LAMP | CF_MESHUV};
    if (n.find("glass") != std::string::npos || n.find("window") != std::string::npos)
        return {C_GLASS, CF_GLASS | CF_MESHUV};
    if (n.find("brass") != std::string::npos || n.find("gold") != std::string::npos || n.find("copper") != std::string::npos)
        return {C_BRASS, CF_MESHUV};
    if (n.find("iron") != std::string::npos || n.find("steel") != std::string::npos)
        return {C_IRON, CF_MESHUV};
    if (n.find("slate") != std::string::npos || n.find("roof") != std::string::npos)
        return {C_SLATE, CF_MESHUV};
    if (n.find("brick") != std::string::npos)
        return {C_BRICK, CF_MESHUV};
    if (n.find("cobble") != std::string::npos || n.find("pave") != std::string::npos)
        return {C_COBBLE, CF_MESHUV};
    if (n.find("banner") != std::string::npos || n.find("cloth") != std::string::npos)
        return {C_PLANKS, CF_TINT | CF_MESHUV};
    if (n.find("wood") != std::string::npos || n.find("plank") != std::string::npos)
        return {C_PLANKS, CF_MESHUV};
    return {C_STONE, CF_MESHUV};
}

MeshData simplifyGlbPrimitive(const MeshData& src, float maxError, size_t minTris) {
    if (src.indices.size() / 3 <= minTris) return src;
    std::vector<Vec3> pos;
    pos.reserve(src.vertices.size());
    for (const mm::MeshVertex& v : src.vertices) pos.push_back({v.px, v.py, v.pz});
    std::vector<uint32_t> idx = src.indices;
    std::vector<uint32_t> remap;
    const size_t target = std::max(minTris, (src.indices.size() / 3) * 35 / 100);
    mm::simplifyMesh(pos, idx, maxError, target, &remap);
    if (idx.empty() || pos.empty()) return src;
    MeshData out;
    out.vertices.reserve(pos.size());
    for (size_t i = 0; i < pos.size(); ++i) {
        const uint32_t origIdx = i < remap.size() && remap[i] < src.vertices.size() ? remap[i] : 0u;
        mm::MeshVertex mv = src.vertices[origIdx];
        mv.px = pos[i].x;
        mv.py = pos[i].y;
        mv.pz = pos[i].z;
        out.vertices.push_back(mv);
    }
    out.indices = std::move(idx);
    out.computeNormals();
    return out;
}

KitPiece landmarkPlaceholder(Vec3 halfExtents, int bodyLayer = C_STONE, int roofLayer = C_SLATE) {
    Parts m;
    m.at(bodyLayer).append(hs::box({0, halfExtents.y * 0.5f, 0}, {halfExtents.x, halfExtents.y * 0.5f, halfExtents.z}, 0.08f));
    m.at(roofLayer).append(hs::box({0, halfExtents.y + 0.5f, 0}, {halfExtents.x * 0.9f, 0.5f, halfExtents.z * 0.9f}, 0.05f));
    return kit(m, 0.08f, 240.0f, 3600.0f);
}

void applyCustomGlbOverride(const char* name, KitPiece& k) {
    const std::string resolved = resolveAssetPath(std::string("models/city/") + name + ".glb");
    if (resolved.empty()) return;
    std::vector<mm::GlbPrimitive> prims;
    if (!mm::loadGlbPrimitives(resolved, prims) || prims.empty()) return;
    MeshData lod0;
    MeshData lod1;
    for (mm::GlbPrimitive& gp : prims) {
        if (gp.mesh.indices.empty()) continue;
        const auto [layer, flags] = cityMaterialOfName(gp.materialName);
        for (mm::MeshVertex& v : gp.mesh.vertices) {
            v.layer = uint8_t(layer);
            v.flags = flags;
            v.ao = v.a > 0 ? v.a : 255;
            v.a = 255;
        }
        MeshData simp = simplifyGlbPrimitive(gp.mesh, 0.14f, 24);
        lod0.append(gp.mesh, Mat4{});
        lod1.append(simp, Mat4{});
    }
    if (lod0.indices.empty()) return;
    k.lod[0] = std::move(lod0);
    k.lod[1] = lod1.indices.empty() ? k.lod[0] : std::move(lod1);
    k.lod[2] = {};
}

}

void addModelledPieces(std::vector<KitPiece>& k) {
    auto set = [&](Piece p, const char* name, KitPiece v) {
        applyCustomGlbOverride(name, v);
        k[size_t(int(p))] = std::move(v);
    };
    set(Piece::TurretStorey, "turret_storey", kit(turretStorey(), 0.02f, 160, 2200));
    set(Piece::TurretCorbel, "turret_corbel", kit(turretCorbel(), 0.02f, 160, 1800));
    set(Piece::TurretRoof, "turret_roof", kit(turretRoof(), 0.02f, 200, 3200));
    set(Piece::Spire, "spire", kit(spire(), 0.004f, 260, 3600));
    set(Piece::TowerStorey, "tower_storey", kit(towerStorey(), 0.004f, 220, 3200));
    set(Piece::ClockFace, "clock_face", kit(clockFace(), 0.01f, 240, 3200));
    set(Piece::BridgeSegment, "bridge_segment", kit(bridgeSegment(), 0.03f, 160, 1600));
    set(Piece::Airship, "airship", kit(airship(), 0.15f, 360, 4500));
    set(Piece::AetherCrown, "aether_crown", kit(aetherCrown(), 0.012f, 260, 3600));
    set(Piece::StreetArch, "street_arch", kit(streetArch(), 0.02f, 180, 2200));
    set(Piece::HeroStatue, "hero_statue", kit(heroStatue(), 0.04f, 200, 2800));
    set(Piece::AetherOrrery, "aether_orrery", kit(aetherOrrery(), 0.05f, 240, 3000));
    set(Piece::HarborShip, "harbor_ship", kit(harborShip(), 0.12f, 320, 4000));
    set(Piece::HarborCrane, "harbor_crane", kit(harborCrane(), 0.06f, 220, 3000));
    set(Piece::PierDeck, "pier_deck", kit(pierDeck(), 0.06f, 240, 3000));
    set(Piece::Banner, "banner", kit(banner(), 0.02f, 150, 1600));
    set(Piece::Windmill, "windmill", kit(windmill(), 0.08f, 300, 4000));
    set(Piece::ElevatorPavilion, "elevator_pavilion", kit(elevatorPavilion(), 0.04f, 220, 2800));
    set(Piece::GrandCathedral, "grand_cathedral", landmarkPlaceholder({16.0f, 52.0f, 24.0f}, C_STONE, C_SLATE));
    set(Piece::StoneViaduct, "stone_viaduct", landmarkPlaceholder({18.0f, 14.0f, 4.5f}, C_STONE, C_COBBLE));
    set(Piece::TriumphalArch, "triumphal_arch", landmarkPlaceholder({9.0f, 16.0f, 3.5f}, C_STONE, C_BRASS));
    set(Piece::FoundryReactor, "foundry_reactor", landmarkPlaceholder({14.0f, 42.0f, 14.0f}, C_IRON, C_BRASS));
    set(Piece::ObservatoryDome, "observatory_dome", landmarkPlaceholder({12.0f, 34.0f, 12.0f}, C_STONE, C_BRASS));
    set(Piece::ClockCitadel, "clock_citadel", landmarkPlaceholder({6.0f, 52.0f, 6.0f}, C_STONE, C_SLATE));
    set(Piece::DrydockGantry, "drydock_gantry", landmarkPlaceholder({12.0f, 24.0f, 17.0f}, C_IRON, C_PLANKS));
}

}  // namespace game
