#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <map>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "engine/anim/clip.hpp"
#include "engine/anim/skeleton.hpp"
#include "engine/core/jobs.hpp"
#include "engine/core/vecmath.hpp"
#include "engine/core/rng.hpp"
#include "engine/gfx/font_atlas.hpp"
#include "engine/render/art_style.hpp"
#include "engine/render/draw_order.hpp"
#include "engine/render/gaslight_math.hpp"
#include "engine/render/glb_loader.hpp"
#include "engine/render/isosurface.hpp"
#include "engine/render/lod_fade.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/texgen.hpp"
#include "engine/render/scan_material.hpp"
#include "engine/render/simplify.hpp"
#include "engine/render/surface_frame.hpp"
#include "engine/render/texture_budget.hpp"
#include "engine/terrain/heightfield.hpp"
#include "engine/world/bounce_bake.hpp"
#include "engine/world/camera_collision.hpp"
#include "engine/world/mesh_collision.hpp"
#include "game/content/spark_budget.hpp"
#include "tests/test.hpp"

using namespace mm;

TEST("Reverse-Z: nah -> 1, unendlich -> 0, Frustum ohne Far-Plane") {
    const Mat4 p = Mat4::perspectiveReverseZ(1.0f, 16.f / 9, 0.1f);
    CHECK_NEAR(p.project({0, 0, -0.1f}).z, 1.0, 1e-5);
    CHECK(p.project({0, 0, -1000.0f}).z < 1e-3f);
    CHECK(p.project({0, 0, -1000.0f}).z > 0.0f);
    const Mat4 vp = p * Mat4::lookAt({0, 0, 0}, {0, 0, -1}, {0, 1, 0});
    const Frustum f = Frustum::fromMatrix(vp);
    CHECK_EQ(f.count, 5);  // the infinite far plane is dropped
    CHECK(f.sphereVisible({0, 0, -5000}, 1));
    CHECK(!f.sphereVisible({0, 0, 5}, 1));
    CHECK(!f.sphereVisible({-500, 0, -10}, 1));
}

TEST("Mat4: Inverse und Quaternion-Rotation") {
    const Mat4 m = Mat4::trs({1, 2, 3}, Quat::euler(0.3f, 1.1f, -0.4f), {2, 2, 2});
    const Mat4 id = m * m.inverse();
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) CHECK_NEAR(id(r, c), r == c ? 1.0 : 0.0, 1e-4);
    const Quat q = Quat::axisAngle({0, 1, 0}, PI / 2);
    const Vec3 v = q.rotate({1, 0, 0});
    CHECK_NEAR(v.x, 0, 1e-5);
    CHECK_NEAR(v.z, -1, 1e-5);
    const Vec3 w = Mat4::rotate(q).transformDir({1, 0, 0});
    CHECK_NEAR(w.z, -1, 1e-5);
}

TEST("MeshData::append: Normalen bleiben bei ungleicher Skalierung senkrecht") {
    // a sloped triangle (normal not along an axis), stretched 4x in y and rotated
    MeshData t;
    const Vec3 a{0, 0, 0}, b{1, 0, 0}, c{0, 1, 1};
    const Vec3 n = normalize(cross(b - a, c - a));
    t.vertex(a, n, 0, 0);
    t.vertex(b, n, 1, 0);
    t.vertex(c, n, 0, 1);
    t.indices = {0, 1, 2};
    const Mat4 xf = Mat4::translate({3, 1, -2}) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, 0.7f)) * Mat4::scale({1.0f, 4.0f, 0.5f});
    MeshData m;
    m.append(t, xf);
    const Vec3 p0{m.vertices[0].px, m.vertices[0].py, m.vertices[0].pz}, p1{m.vertices[1].px, m.vertices[1].py, m.vertices[1].pz},
        p2{m.vertices[2].px, m.vertices[2].py, m.vertices[2].pz};
    const Vec3 want = normalize(cross(p1 - p0, p2 - p0));
    auto unpack = [](uint32_t v, int s) {
        int32_t q = int32_t((v >> s) & 0x3ff);
        if (q & 0x200) q -= 0x400;
        return float(q) / 511.f;
    };
    for (const MeshVertex& v : m.vertices) {
        const Vec3 got{unpack(v.normal, 0), unpack(v.normal, 10), unpack(v.normal, 20)};
        CHECK(dot(got, want) > 0.998f);
        CHECK_NEAR(length(got), 1.0, 0.01);
    }
}

TEST("Jobs: Hintergrundarbeit laesst dem Spiel die Haelfte der Arbeiter") {
    JobSystem jobs(4);
    JobSystem::Counter counter;
    std::atomic<int> running{0}, most{0};
    for (int k = 0; k < 24; ++k)
        jobs.runBackground(counter, [&] {
            const int now = ++running;
            for (int seen = most; seen < now && !most.compare_exchange_weak(seen, now);) {}
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            --running;
        });
    jobs.wait(counter);
    CHECK(most >= 1);
    CHECK(most <= 2);
}

TEST("Job-System: parallelFor deckt jeden Index genau einmal ab") {
    JobSystem jobs(3);
    std::vector<std::atomic<int>> hits(10000);
    jobs.parallelFor(10000, 37, [&](int b, int e) {
        for (int i = b; i < e; ++i) hits[size_t(i)]++;
    });
    for (auto& h : hits) CHECK_EQ(h.load(), 1);
    // nested parallelism must not deadlock
    std::atomic<int> sum{0};
    jobs.parallelFor(8, 1, [&](int, int) { jobs.parallelFor(8, 1, [&](int, int) { sum++; }); });
    CHECK_EQ(sum.load(), 64);
}

TEST("Heightfield: deterministisch, stetig, abwechslungsreich") {
    Heightfield a, b, c;
    a.seed = b.seed = 7;
    c.seed = 8;
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 2000; ++i) {
        const float x = float(i) * 13.7f - 9000, z = float(i % 97) * 41.3f - 2000;
        const float h = a.height(x, z);
        CHECK_EQ(h, b.height(x, z));
        CHECK(std::abs(a.height(x + 0.05f, z) - h) < 0.6f);  // no jumps
        lo = std::min(lo, h);
        hi = std::max(hi, h);
    }
    CHECK(hi - lo > 80);  // hills and valleys
    CHECK(lo < 0);        // some water
    CHECK(a.height(100, 200) != c.height(100, 200));
    const Vec3 n = a.normal(10, 10);
    CHECK_NEAR(length(n), 1.0, 1e-4);
    CHECK(n.y > 0);
    const float f = a.forest(123, 456);
    CHECK(f >= 0 && f <= 1);
}

TEST("Heightfield: Plateau ist innen flach, aussen unveraendert, stetig am Rand") {
    Heightfield a, b;
    a.seed = b.seed = 7;
    b.plateau = {-50, -40, 60, 30, 12.5f, 40};
    for (int i = 0; i < 400; ++i) {
        const float x = float(i % 20) * 5.4f - 49.0f, z = float(i / 20) * 3.4f - 39.0f;
        CHECK_EQ(b.height(x, z), 12.5f);
        CHECK_EQ(b.height(x, z, 5), 12.5f);
        CHECK_EQ(b.naturalHeight(x, z), a.height(x, z));
    }
    CHECK_EQ(b.height(150, 0), a.height(150, 0));  // beyond the blend zone
    CHECK_EQ(b.forest(150, 0), a.forest(150, 0));
    CHECK_EQ(b.forest(0, 0), 0.0f);                  // no forest in the district
    for (float x = 55; x < 110; x += 0.25f) CHECK(std::abs(b.height(x + 0.25f, 0) - b.height(x, 0)) < 0.6f);
}

TEST("Heightfield: GLSL-Hoehe mischt das Plateau wie die C++-Version") {
    // invariant 1 (CPU and GPU height bit-for-bit): the GPU path must blend the same mask into the same
    // natural height, read from the uniform block the renderer fills at PLATEAU_UBO
    const std::string& g = Heightfield::glsl();
    CHECK(g.find("layout(std140, binding = " + std::to_string(Heightfield::PLATEAU_UBO) + ") uniform Plateau") != std::string::npos);
    CHECK(g.find("return 1.0 - smoothstep(0.0, u_plateauParam.y, sqrt(dx * dx + dz * dz));") != std::string::npos);
    CHECK(g.find("h = h * (1.0 - m) + plateauElevation(xz) * m;") != std::string::npos);
    CHECK(g.find("return h * (1.0 - b) + u_basinParam.x * b;") != std::string::npos);
    CHECK(g.find("float keep = 1.0 - m * m * (3.0 - 2.0 * m);") != std::string::npos);
    Heightfield b;
    b.plateau = {-50, -40, 60, 30, 12.5f, 40};
    CHECK_EQ(b.plateauMask(0, 0), 1.0f);
    CHECK_NEAR(b.plateauMask(80, 0), 0.5, 1e-6);
    CHECK_EQ(b.plateauMask(100.5f, 0), 0.0f);
    CHECK_EQ(b.height(0, 0), 12.5f);
    b.plateau.tierStep = 4.0f;
    b.plateau.tierSpan = 40.0f;
    b.plateau.mode = 1.0f;
    const float hMid = b.height(0, 0);
    const float hEdge = b.height(45, 0);
    CHECK(hMid - hEdge >= 4.0f);
}

TEST("Two-Bone-IK erreicht erreichbare Ziele exakt") {
    const float l1 = 0.44f, l2 = 0.43f;
    for (Vec2 t : {Vec2{0.1f, 0.7f}, Vec2{-0.2f, 0.6f}, Vec2{0.3f, 0.5f}, Vec2{0.0f, 0.86f}}) {
        float hip, knee;
        twoBoneIK(l1, l2, t, hip, knee);
        // forward kinematics in the same convention: angle from straight down, forward positive
        const Vec2 kneeP{std::sin(hip) * l1, std::cos(hip) * l1};
        const float a2 = hip - knee;
        const Vec2 foot{kneeP.x + std::sin(a2) * l2, kneeP.y + std::cos(a2) * l2};
        CHECK_NEAR(foot.x, t.x, 1e-3);
        CHECK_NEAR(foot.y, t.y, 1e-3);
        CHECK(knee >= 0);  // knees never bend the wrong way
    }
}

TEST("Skelett: Vorwaertskinematik verkettet Gelenke") {
    Skeleton s;
    const int a = s.add("a", -1, {0, 1, 0});
    const int b = s.add("b", a, {0, -0.5f, 0});
    Pose p(s.size());
    p.rotation[size_t(a)] = Quat::axisAngle({0, 0, 1}, PI / 2);
    std::vector<Mat4> w;
    computeWorld(s, p, Mat4{}, w);
    const Vec3 pb = w[size_t(b)].transformPoint({0, 0, 0});
    CHECK_NEAR(pb.x, 0.5, 1e-5);
    CHECK_NEAR(pb.y, 1.0, 1e-5);
}

TEST("Textursynthese: kachelbar und parallel deterministisch") {
    JobSystem jobs(2);
    auto recipe = [](float u, float v, const TexNoise& n) {
        MaterialSample s;
        s.height = n.fbm(u, v, 4, 4);
        s.r = s.g = s.b = s.height;
        return s;
    };
    const MaterialPixels a = synthesizeMaterial(jobs, 64, 9, recipe, 4);
    const MaterialPixels b = synthesizeMaterial(jobs, 64, 9, recipe, 4);
    CHECK(a.albedo == b.albedo);
    // periodic noise: the left and right border columns are continuous
    TexNoise n{3};
    CHECK_NEAR(n.fbm(0.0f, 0.3f, 4, 4), n.fbm(1.0f, 0.3f, 4, 4), 1e-4);
}

// ---------------------------------------------------------------------------- texture compression

namespace {
double psnr(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    double se = 0;
    for (size_t i = 0; i < a.size(); ++i) se += (double(a[i]) - double(b[i])) * (double(a[i]) - double(b[i]));
    const double mse = se / double(a.size());
    return mse <= 0 ? 99.0 : 10.0 * std::log10(255.0 * 255.0 / mse);
}
std::vector<uint8_t> decodeBC7Image(const std::vector<uint8_t>& blocks, int w, int h) {
    std::vector<uint8_t> out(size_t(w) * size_t(h) * 4);
    for (int by = 0; by < h / 4; ++by)
        for (int bx = 0; bx < w / 4; ++bx) {
            uint8_t px[64];
            CHECK(tex::decodeBC7(blocks.data() + (size_t(by) * size_t(w / 4) + size_t(bx)) * 16, px));
            for (int p = 0; p < 16; ++p)
                for (int c = 0; c < 4; ++c) out[((size_t(by) * 4 + size_t(p >> 2)) * size_t(w) + size_t(bx) * 4 + size_t(p & 3)) * 4 + size_t(c)] = px[p * 4 + c];
        }
    return out;
}
}  // namespace

TEST("BC7: flache Bloecke exakt, Rauschtextur mit hoher Qualitaet") {
    uint8_t flat[64], enc[16], dec[64];
    for (int p = 0; p < 16; ++p) flat[p * 4] = 200, flat[p * 4 + 1] = 17, flat[p * 4 + 2] = 99, flat[p * 4 + 3] = 255;
    tex::encodeBC7(flat, enc);
    CHECK(tex::decodeBC7(enc, dec));
    int maxErr = 0;
    for (int i = 0; i < 64; ++i) maxErr = std::max(maxErr, std::abs(int(flat[i]) - int(dec[i])));
    CHECK(maxErr <= 1);  // 7-bit endpoints + p-bit reproduce any 8-bit colour within 1

    // natural-looking texture: correlated colour noise, roughness in alpha
    const int W = 64;
    TexNoise n{5};
    std::vector<uint8_t> img(size_t(W) * W * 4);
    for (int y = 0; y < W; ++y)
        for (int x = 0; x < W; ++x) {
            const float a = n.fbm(float(x) / W, float(y) / W, 4, 5), b = n.fbm(float(x) / W + 0.3f, float(y) / W, 8, 3);
            uint8_t* p = &img[(size_t(y) * W + size_t(x)) * 4];
            p[0] = uint8_t(60 + a * 120), p[1] = uint8_t(80 + a * 100), p[2] = uint8_t(30 + b * 40), p[3] = uint8_t(150 + b * 100);
        }
    const auto blocks = tex::compressBC7(img.data(), W, W);
    CHECK_EQ(blocks.size(), size_t(W / 4) * (W / 4) * 16);
    CHECK(psnr(img, decodeBC7Image(blocks, W, W)) > 40.0);
}

TEST("BC7: Rauheit unabhaengig von der Farbe -> Modi 4/5, Qualitaet haelt (Regression)") {
    // colour edges plus high-frequency roughness that does not follow the colour (grass, forest floor): mode 6's
    // single RGBA line cannot fit both; the split modes must lift alpha well above it
    const int W = 64;
    TexNoise n{11};
    Rng rng(3);
    std::vector<uint8_t> img(size_t(W) * W * 4);
    for (int y = 0; y < W; ++y)
        for (int x = 0; x < W; ++x) {
            const float a = n.fbm(float(x) / W, float(y) / W, 8, 4);
            uint8_t* p = &img[(size_t(y) * W + size_t(x)) * 4];
            p[0] = uint8_t(40 + a * 90), p[1] = uint8_t(60 + a * 120), p[2] = uint8_t(20 + a * 30);
            p[3] = uint8_t(120 + rng.nextU32() % 100);
        }
    const auto blocks = tex::compressBC7(img.data(), W, W);
    const auto dec = decodeBC7Image(blocks, W, W);
    int split = 0;
    for (size_t b = 0; b < blocks.size(); b += 16) split += tex::bc7Mode(&blocks[b]) != 6;
    CHECK(split > 0);
    std::vector<uint8_t> a0, a1, c0, c1;
    for (size_t i = 0; i < img.size(); ++i) ((i & 3) == 3 ? a0 : c0).push_back(img[i]), ((i & 3) == 3 ? a1 : c1).push_back(dec[i]);
    std::printf("        BC7-Regression: RGB %.2f dB, Rauheit %.2f dB, %d/%zu Bloecke Modus 4/5\n", psnr(c0, c1), psnr(a0, a1), split, blocks.size() / 16);
    CHECK(psnr(c0, c1) > 39.0);  // 40.8 dB at the time of writing (mode 6 only: far lower alpha)
    CHECK(psnr(a0, a1) > 35.0);  // 37.9 dB
}

TEST("BC7: Anker-Index immer gueltig (beliebige Bloecke dekodierbar)") {
    Rng rng(42);
    for (int it = 0; it < 300; ++it) {
        uint8_t px[64], enc[16], dec[64];
        for (uint8_t& v : px) v = uint8_t(rng.intRange(0, 255));
        tex::encodeBC7(px, enc);
        CHECK(tex::decodeBC7(enc, dec));
        // white noise is the worst case for a single line fit; it must still beat the block's mean colour
        std::vector<uint8_t> mean(64);
        for (int c = 0; c < 4; ++c) {
            int sum = 0;
            for (int p = 0; p < 16; ++p) sum += px[p * 4 + c];
            for (int p = 0; p < 16; ++p) mean[size_t(p * 4 + c)] = uint8_t((sum + 8) / 16);
        }
        const std::vector<uint8_t> orig(px, px + 64);
        CHECK(psnr(orig, std::vector<uint8_t>(dec, dec + 64)) >= psnr(orig, mean) - 0.1);
    }
}

TEST("BC7-Array: volle Mipkette, Mittelung in linearem Licht") {
    // layer 0: black/white checker (rgb, sRGB), alpha half; layer 1: flat colour
    const int S = 16;
    std::vector<uint8_t> px(size_t(S) * S * 4 * 2);
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            uint8_t* a = &px[(size_t(y) * S + size_t(x)) * 4];
            const uint8_t v = (x + y) % 2 ? 255 : 0;
            a[0] = a[1] = a[2] = v, a[3] = 128;
            uint8_t* b = a + size_t(S) * S * 4;
            b[0] = 200, b[1] = 120, b[2] = 40, b[3] = 255;
        }
    const tex::DdsTexture t = tex::bakeBC7Array(px.data(), S, 2);
    CHECK_EQ(t.mips, 5);
    CHECK_EQ(t.layers, 2);
    CHECK_EQ(t.format, uint32_t(tex::DXGI_BC7_UNORM_SRGB));
    CHECK_EQ(t.data.size(), t.layerSize() * 2);
    uint8_t dec[64];
    CHECK(tex::decodeBC7(t.data.data() + t.offset(0, 1), dec));  // 8x8 mip: linear mean 0.5 -> sRGB ~188
    CHECK(std::abs(int(dec[0]) - 188) <= 2);
    CHECK(std::abs(int(dec[3]) - 128) <= 2);
    CHECK(tex::decodeBC7(t.data.data() + t.offset(1, 4), dec));  // 1x1 mip of the flat layer keeps its colour
    CHECK(std::abs(int(dec[0]) - 200) <= 2 && std::abs(int(dec[1]) - 120) <= 2 && std::abs(int(dec[2]) - 40) <= 2);
}

TEST("BC5-Normalen-Array: Mips mitteln und renormieren, flach bleibt flach") {
    // layer 0: stripes of normals tilted +-x (they average to straight up), layer 1: constant tilt,
    // layer 2: checker of (0.8,0,0.6) / (0,0.8,0.6), whose mean (0.4,0.4,0.6) only reads right renormalised
    const int S = 8, L = 3;
    std::vector<uint8_t> px(size_t(S) * S * 4 * L);
    auto enc = [](float v) { return uint8_t(std::lround((v * 0.5f + 0.5f) * 255.0f)); };
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            uint8_t* a = &px[(size_t(y) * S + size_t(x)) * 4];
            a[0] = enc(x % 2 ? 0.8f : -0.8f), a[1] = enc(0.0f), a[2] = enc(0.6f), a[3] = 77;
            uint8_t* b = a + size_t(S) * S * 4;
            b[0] = enc(0.0f), b[1] = enc(0.6f), b[2] = enc(0.8f), b[3] = 0;
            uint8_t* c = b + size_t(S) * S * 4;
            const bool odd = (x + y) % 2;
            c[0] = enc(odd ? 0.8f : 0.0f), c[1] = enc(odd ? 0.0f : 0.8f), c[2] = enc(0.6f), c[3] = 0;
        }
    const tex::DdsTexture t = tex::bakeBC5NormalArray(px.data(), S, L);
    CHECK_EQ(t.mips, 4);
    CHECK_EQ(t.format, uint32_t(tex::DXGI_BC5_UNORM));
    CHECK_EQ(t.data.size(), t.layerSize() * size_t(L));
    auto texel = [&](int layer, int mip, int ch) {  // first texel of a level, channel 0 = x, 1 = y
        uint8_t v[16];
        tex::decodeBC4(t.data.data() + t.offset(layer, mip) + size_t(ch) * 8, v);
        return float(v[0]) / 127.5f - 1.0f;
    };
    CHECK(std::abs(texel(0, 0, 0) + 0.8f) < 0.02f);  // top level keeps the stripes
    CHECK(std::abs(texel(0, 1, 0)) < 0.02f);         // 2x2 mean (0, 0, 0.6) renormalised to straight up
    CHECK(std::abs(texel(0, 3, 1)) < 0.02f);
    for (int m = 0; m < t.mips; ++m) {               // a constant tilt survives every mip unchanged
        CHECK(std::abs(texel(1, m, 0)) < 0.02f);
        CHECK(std::abs(texel(1, m, 1) - 0.6f) < 0.02f);
    }
    // 0.4 / |(0.4,0.4,0.6)| = 0.485 per axis; an un-renormalised mean would stay at 0.4
    CHECK(std::abs(texel(2, 1, 0) - 0.485f) < 0.02f);
    CHECK(std::abs(texel(2, 1, 1) - 0.485f) < 0.02f);
}

TEST("BC5-Masken-Array: Mips mitteln r und g getrennt, ohne Normalisierung") {
    const int SIZE = 8, LAYERS = 2;
    std::vector<uint8_t> rgba(size_t(SIZE) * SIZE * 4 * LAYERS);
    for (int layer = 0; layer < LAYERS; ++layer)
        for (int y = 0; y < SIZE; ++y)
            for (int x = 0; x < SIZE; ++x) {
                uint8_t* texel = &rgba[(size_t(layer) * SIZE * SIZE + size_t(y) * SIZE + size_t(x)) * 4];
                texel[0] = x % 2 ? 200 : 100;
                texel[1] = layer == 0 ? 40 : 220;
                texel[2] = 255, texel[3] = 0;
            }
    const tex::DdsTexture masks = tex::bakeBC5MaskArray(rgba.data(), SIZE, LAYERS);
    CHECK_EQ(masks.mips, 4);
    CHECK_EQ(masks.format, uint32_t(tex::DXGI_BC5_UNORM));
    CHECK_EQ(masks.data.size(), masks.layerSize() * size_t(LAYERS));
    auto firstTexel = [&](int layer, int mip, int channel) {
        uint8_t decoded[16];
        tex::decodeBC4(masks.data.data() + masks.offset(layer, mip) + size_t(channel) * 8, decoded);
        return int(decoded[0]);
    };
    CHECK(std::abs(firstTexel(0, 0, 0) - 100) <= 2);
    CHECK(std::abs(firstTexel(0, 1, 0) - 150) <= 2);
    CHECK(std::abs(firstTexel(0, 3, 1) - 40) <= 2);
    CHECK(std::abs(firstTexel(1, 3, 1) - 220) <= 2);
}

TEST("BC4/BC5: Fehler hoechstens 1/14 des Blockumfangs") {
    Rng rng(7);
    for (int it = 0; it < 500; ++it) {
        uint8_t v[16], enc[8], dec[16];
        const int lo = rng.intRange(0, 200), span = rng.intRange(0, 255 - lo);
        for (uint8_t& x : v) x = uint8_t(lo + rng.intRange(0, span));
        tex::encodeBC4(v, enc);
        tex::decodeBC4(enc, dec);
        for (int i = 0; i < 16; ++i) CHECK(std::abs(int(v[i]) - int(dec[i])) <= span / 14 + 1);
    }
}

TEST("DDS: Schreiben und Lesen eines BC5-Arrays ist verlustfrei") {
    tex::DdsTexture t;
    t.format = tex::DXGI_BC5_UNORM;
    t.width = t.height = 16;
    t.layers = 3;
    t.mips = 5;
    t.data.resize(t.layerSize() * 3);
    CHECK_EQ(t.layerSize(), size_t(16 * 16 + 4 * 16 + 16 + 16 + 16));  // 4x4,2x2,1x1 blocks + two padded tiny mips
    for (size_t i = 0; i < t.data.size(); ++i) t.data[i] = uint8_t(i * 31u);
    const std::string path = "mm_test_roundtrip.dds";
    CHECK(tex::writeDds(path, t));
    tex::DdsTexture r;
    std::string err;
    CHECK(tex::readDds(path, r, err));
    std::remove(path.c_str());
    CHECK(r.format == t.format && r.width == 16 && r.layers == 3 && r.mips == 5);
    CHECK(r.data == t.data);
    CHECK(!tex::readDds("gibt-es-nicht.dds", r, err) && !err.empty());
}

TEST("Material-Bake: Mip-Kette, Rauheit steigt mit Normalenvarianz, Alpha-Abdeckung bleibt") {
    JobSystem jobs(2);
    MaterialSpec bumpy;
    bumpy.seed = 3;
    bumpy.normalStrength = 12;
    bumpy.aoStrength = 1;
    bumpy.recipe = [](float u, float v, const TexNoise& n) {
        MaterialSample s;
        s.height = n.value(u * 32, v * 32, 32);
        s.alpha = 0.3f;  // roughness
        return s;
    };
    MaterialSpec leaves = bumpy;
    leaves.cutout = true;
    leaves.recipe = [](float u, float v, const TexNoise& n) {
        MaterialSample s;
        s.alpha = n.value(u * 16, v * 16, 16) > 0.62f ? 1.0f : 0.0f;  // sparse opaque blobs
        return s;
    };
    MaterialSpec offset = bumpy;  // modulation layer: alpha is a roughness offset around 0.5
    offset.modulation = true;
    offset.recipe = [](float u, float v, const TexNoise& n) {
        MaterialSample s;
        s.height = n.value(u * 32, v * 32, 32);
        s.alpha = 0.5f;  // neutral: must not drift with the normal variance of lower mips
        return s;
    };
    const std::vector<MaterialField> fields = {synthesizeField(jobs, 64, bumpy), synthesizeField(jobs, 64, leaves),
                                               synthesizeField(jobs, 64, offset)};
    // horizon AO darkens the bumpy material somewhere but never brightens it
    float minAo = 1;
    for (float a : fields[0].ao) {
        minAo = std::min(minAo, a);
        CHECK(a <= 1.0f);
    }
    CHECK(minAo < 0.9f);

    const BakedMaterialArrays b = bakeMaterialArrays(jobs, fields);
    CHECK_EQ(b.albedo.mips, 7);
    CHECK_EQ(b.albedo.layers, 3);
    CHECK(b.albedo.format == tex::DXGI_BC7_UNORM_SRGB && b.normal.format == tex::DXGI_BC5_UNORM);
    auto meanAlpha = [&](int layer, int mip) {
        const int s = b.albedo.mipWidth(mip);
        std::vector<uint8_t> blocks(b.albedo.data.begin() + std::ptrdiff_t(b.albedo.offset(layer, mip)),
                                    b.albedo.data.begin() + std::ptrdiff_t(b.albedo.offset(layer, mip) + b.albedo.levelSize(mip)));
        const auto px = decodeBC7Image(blocks, s, s);
        double sum = 0, covered = 0;
        for (size_t i = 3; i < px.size(); i += 4) sum += px[i], covered += px[i] >= 128;
        return std::pair<double, double>{sum / double(px.size() / 4) / 255.0, covered / double(px.size() / 4)};
    };
    // roughness 0.3 at the top, clearly rougher where the bumps are averaged away
    CHECK_NEAR(meanAlpha(0, 0).first, 0.3, 0.02);
    CHECK(meanAlpha(0, 3).first > 0.4);
    // foliage coverage at a 16x smaller mip stays close to the full-resolution coverage
    const double c0 = meanAlpha(1, 0).second, c4 = meanAlpha(1, 2).second;
    CHECK(c0 > 0.05 && std::abs(c4 - c0) < 0.08);
    // a roughness offset is not a roughness: no Toksvig, the neutral offset stays neutral in every mip
    for (int m = 0; b.albedo.mipWidth(m) >= 4; ++m) CHECK_NEAR(meanAlpha(2, m).first, 0.5, 0.02);
}

TEST("Isoflaeche: Kugel geschlossen, Vertices auf der Flaeche, Dreiecke nach aussen") {
    const Vec3 c{0.1f, -0.2f, 0.05f};
    const float rad = 0.3f, cell = 0.03f;
    const IsoMesh m = polygonize([&](Vec3 p) { return length(p - c) - rad; }, c - Vec3{0.4f, 0.4f, 0.4f}, c + Vec3{0.4f, 0.4f, 0.4f}, cell);
    CHECK(m.positions.size() > 200);
    CHECK_EQ(m.indices.size() % 3, size_t(0));
    float worst = 0;
    for (const Vec3& p : m.positions) worst = std::max(worst, std::abs(length(p - c) - rad));
    CHECK(worst < cell * 0.05f);
    for (size_t i = 0; i < m.positions.size(); ++i) CHECK(dot(m.normals[i], normalize(m.positions[i] - c)) > 0.99f);
    int outward = 0;
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (size_t t = 0; t < m.indices.size(); t += 3) {
        const Vec3 a = m.positions[m.indices[t]], b = m.positions[m.indices[t + 1]], d = m.positions[m.indices[t + 2]];
        outward += dot(cross(b - a, d - a), (a + b + d) * (1.0f / 3) - c) > 0;
        for (int e = 0; e < 3; ++e) {
            const uint32_t i0 = m.indices[t + size_t(e)], i1 = m.indices[t + size_t((e + 1) % 3)];
            edges[{std::min(i0, i1), std::max(i0, i1)}]++;
        }
    }
    CHECK_EQ(size_t(outward), m.indices.size() / 3);
    bool closed = true;
    for (const auto& [e, n] : edges) closed = closed && n == 2;
    CHECK(closed);
}

TEST("Gaslicht-Cluster: Tiefe <-> Scheibe (Reverse-Z, unendlich fern)") {
    ClusterGrid g;
    g.nz = 24, g.near = 0.5f, g.far = 200.0f;
    // depth buffer value -> view depth -> slice; slice starts map back onto themselves
    CHECK_NEAR(viewDepthFromReverseZ(1.0f, 0.08f), 0.08, 1e-6);
    CHECK_NEAR(viewDepthFromReverseZ(0.08f / 37.0f, 0.08f), 37.0, 1e-3);
    CHECK_EQ(g.slice(0.01f), 0);
    CHECK_EQ(g.slice(199.0f), 23);
    CHECK_EQ(g.slice(250.0f), -1);  // beyond the grid: no point lights
    CHECK_EQ(g.slice(viewDepthFromReverseZ(0.0f, 0.08f)), -1);  // sky (depth 0)
    int last = 0;
    for (int k = 1; k < g.nz; ++k) {
        const float s = g.sliceStart(k);
        CHECK_EQ(g.slice(s * 1.0001f), k);
        CHECK_EQ(g.slice(s * 0.9999f), k - 1);
        CHECK_NEAR(g.sliceCoord(s), double(k), 1e-3);
        CHECK(s > g.sliceStart(k - 1));
        last = k;
    }
    CHECK_EQ(last, 23);
    CHECK_NEAR(g.sliceStart(g.nz), 200.0, 1e-2);
    for (float z = 0.0f; z < 199.0f; z += 0.37f) CHECK(g.sliceCoord(z + 0.37f) >= g.sliceCoord(z));  // monotonic, continuous at slice 1
}

TEST("Gaslicht-Cluster: Kugel gegen Cluster-AABB") {
    ClusterGrid g;
    const Mat4 proj = Mat4::perspectiveReverseZ(1.0f, 16.0f / 9.0f, 0.1f);
    const float p00 = proj(0, 0), p11 = proj(1, 1);
    // every point of the view frustum lies in the AABB of the cluster it is binned into
    Rng rng(5);
    for (int i = 0; i < 400; ++i) {
        const float d = float(rng.range(0.05, 190.0));
        const float nx = float(rng.range(-0.999, 0.999)), ny = float(rng.range(-0.999, 0.999));
        const Vec3 p{nx * d / p00, ny * d / p11, -d};
        const int cx = int((nx * 0.5f + 0.5f) * float(g.nx)), cy = int((ny * 0.5f + 0.5f) * float(g.ny)), cz = g.slice(d);
        Vec3 lo, hi;
        g.aabb(cx, cy, cz, p00, p11, lo, hi);
        CHECK(sphereIntersectsAabb(p, 0.001f, lo, hi));
    }
    const Vec3 lo{-1, -1, -1}, hi{1, 1, 1};
    CHECK(sphereIntersectsAabb({0, 0, 0}, 0.1f, lo, hi));
    CHECK(sphereIntersectsAabb({2.9f, 0, 0}, 2.0f, lo, hi));
    CHECK(!sphereIntersectsAabb({3.1f, 0, 0}, 2.0f, lo, hi));
    CHECK(!sphereIntersectsAabb({2.5f, 2.5f, 0}, 2.0f, lo, hi));  // corner: sqrt(2) * 1.5 > 2
    CHECK(sphereIntersectsAabb({2.3f, 2.3f, 0}, 2.0f, lo, hi));
}

TEST("Gaslicht-Cluster: Listen packen und entpacken") {
    for (int lpc : {1, 2, 7, 64, 160, 999}) {
        const int stride = clusterStride(lpc);
        const int maxL = clusterMaxLights(stride);
        CHECK(maxL >= std::min(std::max(lpc, 2), 510));
        CHECK(maxL <= std::min(std::max(lpc, 2), 510) + 1);
        for (int n : {0, 1, 2, 3, maxL - 1, maxL, maxL + 5}) {  // empty, odd tail, full, overflow
            std::vector<uint32_t> idx;
            for (int i = 0; i < n; ++i) idx.push_back(uint32_t(i * 977 + (i & 1) * 65000) % 65536u);
            std::vector<uint32_t> list(size_t(stride) + 1, 0xDEADBEEFu);  // sentinel behind the cluster
            const int stored = packClusterList(idx, list.data(), stride);
            CHECK_EQ(stored, std::min(n, maxL));
            CHECK_EQ(list[0], uint32_t(stored));
            for (int i = 0; i < stored; ++i) CHECK_EQ(clusterListIndex(list.data(), i), idx[size_t(i)]);
            CHECK_EQ(list[size_t(stride)], 0xDEADBEEFu);
        }
    }
}

TEST("Gaslicht: Abfall endet genau am Radius") {
    for (float r : {2.0f, 8.0f, 25.0f}) {
        CHECK_EQ(lightAttenuation(r, r), 0.0f);
        CHECK_EQ(lightAttenuation(r * 1.5f, r), 0.0f);
        CHECK(lightAttenuation(r * 0.99f, r) > 0.0f);
        CHECK(lightAttenuation(r * 0.99f, r) < 0.001f);
        float prev = 1e9f;
        for (float d = 0; d < r; d += r / 50) {
            const float a = lightAttenuation(d, r);
            CHECK(a <= prev);
            prev = a;
        }
    }
    // finite at the centre, zero (no NaN) for degenerate radii
    CHECK_NEAR(lightAttenuation(0, 8), 1.0f / LIGHT_SOFT2, 1e-4);
    for (float r : {0.0f, -1.0f}) {
        CHECK_EQ(lightAttenuation(0, r), 0.0f);
        CHECK_EQ(lightAttenuation(1, r), 0.0f);
    }
    // inverse square in the middle of the range: 2 m -> ~1/4 of 1 m
    CHECK_NEAR(lightAttenuation(2, 40) / lightAttenuation(1, 40), (1 + LIGHT_SOFT2) / (4 + LIGHT_SOFT2), 1e-3);
}

TEST("Dampf: Spawn deterministisch, im Emitter, Slots im Budget") {
    SteamEmitter e;
    e.pos = {10, 2, -5};
    e.dir = normalize(Vec3{0.2f, 1, 0});
    e.size = 0.6f;
    const SteamSpawn a = steamSpawn(e, 17, 3), b = steamSpawn(e, 17, 3), c = steamSpawn(e, 17, 4), d = steamSpawn(e, 18, 3);
    CHECK_EQ(a.pos.x, b.pos.x);
    CHECK_EQ(a.vel.y, b.vel.y);
    CHECK_EQ(a.life, b.life);
    CHECK(a.pos.x != c.pos.x || a.pos.z != c.pos.z);
    CHECK(a.pos.x != d.pos.x || a.pos.z != d.pos.z);
    for (uint32_t s = 0; s < 300; ++s) {
        const SteamSpawn p = steamSpawn(e, s, s / 7);
        CHECK(length(p.pos - e.pos) <= e.size * 0.5f + 1e-4f);
        CHECK(dot(p.vel, e.dir) > 1.5f);
        CHECK(p.life >= STEAM_LIFE * 0.7f - 1e-4f && p.life <= STEAM_LIFE * 1.3f + 1e-4f);
    }
    std::vector<SteamEmitter> es(3, e);
    es[1].rate = 40;
    es[2].rate = 0;
    const std::vector<int> n = steamSlots(es, 100000);
    CHECK_EQ(n[0], int(std::lround(e.rate * STEAM_LIFE)));
    CHECK_EQ(n[2], 0);
    const std::vector<int> m = steamSlots(es, 60);
    CHECK(m[0] + m[1] + m[2] <= 60);
    CHECK(m[1] > m[0] * 2);
}

// ---- texture budget / streaming bookkeeping (engine/render/texture_budget.hpp)
namespace {
texbudget::SetInfo bcSet(int size, int arrays, int layers, int priority) {
    texbudget::SetInfo s;
    s.size = size;
    s.priority = priority;
    s.minSize = 256;
    for (int w = size; w >= 1; w /= 2) s.levelBytes.push_back(tex::levelBytes(tex::DXGI_BC7_UNORM, w, w) * size_t(arrays * layers));
    return s;
}
}  // namespace

TEST("Texturbudget: alles passt -> keine Mips weg; knapp -> niedrige Prioritaet zuerst") {
    const std::vector<texbudget::SetInfo> sets = {bcSet(2048, 3, 5, 3), bcSet(2048, 3, 4, 2), bcSet(2048, 3, 8, 3)};
    size_t total = 0;
    for (const auto& s : sets) total += texbudget::setBytes(s, 0);
    CHECK(texbudget::chooseSkips(sets, total) == (std::vector<int>{0, 0, 0}));
    // 1 byte short: only the low-priority vegetation set loses its top level
    CHECK(texbudget::chooseSkips(sets, total - 1) == (std::vector<int>{0, 1, 0}));
    // impossible budget: every set stops at its minimum size (256 px = skip 3), never below
    const auto skip = texbudget::chooseSkips(sets, 1);
    for (size_t i = 0; i < sets.size(); ++i) CHECK_EQ(sets[i].size >> skip[i], 256);
}

TEST("Texturbudget: Potato auf 6-GB-Karte behaelt volle 2K-Saetze, 4K-Dateien fallen auf 2K") {
    const size_t potato = size_t(512) << 20;
    const size_t budget = texbudget::effectiveBudget(potato, int64_t(6) * 1024 * 1024);  // RTX 2060
    CHECK_EQ(budget, potato);
    // terrain, vegetation, characters at 2K (+ skin): ~300 MiB -> untouched
    std::vector<texbudget::SetInfo> sets = {bcSet(2048, 3, 5, 3), bcSet(2048, 3, 4, 2), bcSet(2048, 3, 8, 3), bcSet(2048, 2, 3, 4)};
    for (int s : texbudget::chooseSkips(sets, budget)) CHECK_EQ(s, 0);
    // the same sets baked at 4K (MM_TEX_ULTRA): the big sets drop exactly one level to 2K (none lower), the
    // high-priority skin keeps 4K because the rest then fits
    for (auto& s : sets) s = bcSet(4096, int(s.levelBytes[0] / (4u << 20)), 1, s.priority);
    const auto skip = texbudget::chooseSkips(sets, budget);
    CHECK(skip == (std::vector<int>{1, 1, 1, 0}));
    size_t total = 0;
    for (size_t i = 0; i < sets.size(); ++i) total += texbudget::setBytes(sets[i], skip[i]);
    CHECK(total <= budget);
    // small card: the driver-reported size caps the budget
    CHECK_EQ(texbudget::effectiveBudget(size_t(3072) << 20, int64_t(2) * 1024 * 1024), size_t(1024) << 20);
    CHECK_EQ(texbudget::effectiveBudget(potato, 0), potato);
}

TEST("Textur-Streaming: Min-LOD sinkt erst, wenn eine Stufe in allen Ebenen und alle groeberen da sind") {
    texbudget::MipResidency r;
    r.init(12, 3, 4);  // levels 4..11 = synchronously loaded tail
    CHECK_EQ(r.resident, 4);
    CHECK(!r.complete());
    CHECK(!r.markLayer(2));  // finer level first: not contiguous yet
    CHECK(!r.markLayer(2));
    CHECK(!r.markLayer(2));
    CHECK(!r.markLayer(3));
    CHECK(!r.markLayer(3));
    CHECK_EQ(r.resident, 4);
    CHECK(r.markLayer(3));  // level 3 complete -> 3, and level 2 was complete already -> 2
    CHECK_EQ(r.resident, 2);
    CHECK(!r.markLayer(3));  // duplicates and out-of-range are ignored
    CHECK(!r.markLayer(40));
    for (int l = 0; l < 3; ++l) r.markLayer(1);
    for (int l = 0; l < 2; ++l) CHECK(!r.markLayer(0));
    CHECK(r.markLayer(0));
    CHECK(r.complete());

    std::vector<texbudget::Chunk> chunks = {{0, 0, 0, 2048, 1}, {1, 1, 0, 512, 1}, {0, 1, 0, 1024, 1}, {2, 0, 0, 512, 3}, {1, 0, 1, 1024, 1}};
    texbudget::sortChunks(chunks);
    CHECK_EQ(chunks[0].texture, 2);  // 512 px, higher priority first
    CHECK_EQ(chunks[1].texture, 1);
    CHECK_EQ(chunks[2].width, 1024);
    CHECK_EQ(chunks[4].width, 2048);  // the largest level last
}

// ---- photo scans (engine/render/scan_material.hpp)
TEST("Fotoscan: DirectX-Normalen -> OpenGL kippt nur Gruen, Feld zeigt +Y nach oben") {
    std::vector<uint8_t> n = {128, 30, 255, 200, 255, 128};
    scan::directXToOpenGL(n);
    CHECK(n == (std::vector<uint8_t>{128, 225, 255, 200, 0, 128}));
    scan::directXToOpenGL(n);
    CHECK(n == (std::vector<uint8_t>{128, 30, 255, 200, 255, 128}));  // involution

    // a bump whose DX normal points "down" in green must come out as +Y in the field (the shader convention)
    scan::ScanLayer l;
    l.size = 4;
    const size_t px = 16;
    l.albedo.assign(px * 3, 188);
    l.rough.assign(px, 128);
    l.ao.assign(px, 255);
    l.height.resize(px);
    for (size_t i = 0; i < px; ++i) l.height[i] = uint8_t(i * 16);
    l.normal.resize(px * 3);
    for (size_t i = 0; i < px; ++i) l.normal[i * 3] = 128, l.normal[i * 3 + 1] = 40, l.normal[i * 3 + 2] = 230;  // DX: y < 0
    l.normalDirectX = true;
    const MaterialField fdx = scan::toField(l);
    CHECK(fdx.normal[1] > 0.5f);
    l.normalDirectX = false;
    const MaterialField fgl = scan::toField(l);
    CHECK_NEAR(fgl.normal[1], -fdx.normal[1], 1e-5);
    CHECK_NEAR(fgl.normal[0] * fgl.normal[0] + fgl.normal[1] * fgl.normal[1] + fgl.normal[2] * fgl.normal[2], 1.0, 1e-4);
    // sRGB 188 -> linear ~0.5, roughness passes through, height stretched to [0, 1]
    CHECK_NEAR(fgl.albedo[0], 0.5, 0.01);
    CHECK_NEAR(fgl.alpha[0], 128.0 / 255.0, 1e-5);
    float hmin = 1, hmax = 0;
    for (float h : fgl.height) hmin = std::min(hmin, h), hmax = std::max(hmax, h);
    CHECK_NEAR(hmin, 0.0, 1e-5);
    CHECK_NEAR(hmax, 1.0, 1e-5);
}

namespace {
mm::MaterialField brownLeatherScan() {
    mm::MaterialField scan;
    scan.size = 2;
    scan.albedo = {0.2f, 0.1f, 0.05f, 0.6f, 0.3f, 0.15f, 0.2f, 0.1f, 0.05f, 0.6f, 0.3f, 0.15f};
    scan.alpha = {0.3f, 0.7f, 0.3f, 0.7f};
    return scan;
}

mm::MaterialField flatRecipe(float multiplierHalf) {
    mm::MaterialField recipe;
    recipe.size = 2;
    recipe.albedo = std::vector<float>(12, multiplierHalf);
    recipe.alpha = std::vector<float>(4, 0.5f);
    return recipe;
}
}  // namespace

TEST("Fotoscan: Farbabgleich zieht den Mittelwert zum Rezept, Kontrast bleibt") {
    mm::MaterialField scan, ref;
    scan.size = ref.size = 2;
    scan.albedo = {0.2f, 0.4f, 0.1f, 0.6f, 0.8f, 0.3f, 0.2f, 0.4f, 0.1f, 0.6f, 0.8f, 0.3f};
    ref.albedo = {0.1f, 0.3f, 0.1f, 0.1f, 0.3f, 0.1f, 0.1f, 0.3f, 0.1f, 0.1f, 0.3f, 0.1f};
    mm::MaterialField full = scan;
    const std::array<float, 3> g = mm::scan::matchAlbedoMean(full, ref, 1.0f);
    CHECK_NEAR(g[0], 0.25f, 1e-4f);
    CHECK_NEAR(g[1], 0.5f, 1e-4f);
    CHECK_NEAR(full.albedo[0] + full.albedo[3], 0.2f, 1e-4f);
    CHECK_NEAR(full.albedo[3] / full.albedo[0], 3.0f, 1e-3f);
    mm::MaterialField none = scan;
    mm::scan::matchAlbedoMean(none, ref, 0.0f);
    CHECK(none.albedo == scan.albedo);
}

TEST("Fotoscan: Modulation behaelt nur die relative Struktur, Mittel wie das Rezept") {
    mm::MaterialField scan = brownLeatherScan();
    mm::scan::toModulation(scan, flatRecipe(0.5f), {1.0f, 0.0f, 0.5f});
    CHECK(scan.modulation);
    CHECK_NEAR(scan.albedo[0] + scan.albedo[3], 1.0f, 1e-4f);
    CHECK_NEAR(scan.albedo[2] + scan.albedo[5], 1.0f, 1e-4f);
    CHECK_NEAR(scan.albedo[0], scan.albedo[2], 1e-5f);
    CHECK_NEAR(scan.albedo[3] / scan.albedo[0], 3.0f, 1e-3f);
    CHECK_NEAR(scan.alpha[0], 0.4f, 1e-5f);
    CHECK_NEAR(scan.alpha[1], 0.6f, 1e-5f);
}

TEST("Fotoscan: Modulation folgt dem Rezeptmittel und skaliert den Kontrast") {
    mm::MaterialField full = brownLeatherScan();
    mm::scan::toModulation(full, flatRecipe(0.4f), {1.0f, 0.0f, 1.0f});
    CHECK_NEAR((full.albedo[1] + full.albedo[4]) * 0.5f, 0.4f, 1e-4f);
    CHECK_NEAR(full.alpha[0], 0.3f, 1e-5f);
    mm::MaterialField soft = brownLeatherScan();
    mm::scan::toModulation(soft, flatRecipe(0.4f), {0.3f, 0.0f, 0.6f});
    CHECK_NEAR(soft.albedo[4] - soft.albedo[1], 0.3f * (full.albedo[4] - full.albedo[1]), 1e-4f);
    CHECK_NEAR((soft.albedo[1] + soft.albedo[4]) * 0.5f, 0.4f, 1e-4f);
    CHECK_NEAR(soft.alpha[1], 0.62f, 1e-5f);
}

TEST("Fotoscan: Modulation mit Farbanteil behaelt den Farbton der Abweichung") {
    mm::MaterialField scan;
    scan.size = 2;
    scan.albedo = {0.4f, 0.2f, 0.2f, 0.2f, 0.4f, 0.2f, 0.4f, 0.2f, 0.2f, 0.2f, 0.4f, 0.2f};
    scan.alpha = std::vector<float>(4, 0.5f);
    mm::MaterialField grey = scan;
    mm::scan::toModulation(grey, flatRecipe(0.5f), {1.0f, 0.0f, 1.0f});
    mm::scan::toModulation(scan, flatRecipe(0.5f), {1.0f, 1.0f, 1.0f});
    CHECK(scan.albedo[0] > scan.albedo[1]);
    CHECK(scan.albedo[4] > scan.albedo[3]);
    CHECK(grey.albedo[0] < grey.albedo[3]);
    CHECK_NEAR(grey.albedo[0], grey.albedo[1], 1e-5f);
    CHECK_NEAR(grey.alpha[2], 0.5f, 1e-6f);
}

TEST("Fotoscan: Kachelgroessen aus scan_<satz>_tiles.txt, Unsinn wird 0 oder begrenzt") {
    std::istringstream tiles("2.5\n0\n-3\n250\n0.35\n");
    const std::array<float, mm::scan::MAX_TILE_LAYERS> t = mm::scan::readTileSizes(tiles);
    CHECK_NEAR(t[0], 2.5f, 1e-6f);
    CHECK_EQ(t[1], 0.0f);
    CHECK_EQ(t[2], 0.0f);
    CHECK_NEAR(t[3], 100.0f, 1e-6f);
    CHECK_NEAR(t[4], 0.35f, 1e-6f);
    CHECK_EQ(t[5], 0.0f);
    std::istringstream broken("1.5\nkaputt\n3\n");
    const std::array<float, mm::scan::MAX_TILE_LAYERS> b = mm::scan::readTileSizes(broken);
    CHECK_NEAR(b[0], 1.5f, 1e-6f);
    CHECK_EQ(b[1], 0.0f);
    CHECK_EQ(b[2], 0.0f);
    std::istringstream empty("");
    CHECK_EQ(mm::scan::readTileSizes(empty)[0], 0.0f);
}

TEST("Fotoscan: synthetische MMSC-Datei wird zur Modulationsebene mit echter Kachel") {
    scan::ScanLayer l;
    l.size = 4;
    l.tileMetres = 0.35f;
    for (int i = 0; i < 16; ++i) {
        const uint8_t v = (i % 2) ? 200 : 100;
        l.albedo.insert(l.albedo.end(), {v, uint8_t(v / 2), uint8_t(v / 4)});
        l.rough.push_back((i % 2) ? 180 : 80);
    }
    l.normal.assign(16 * 3, 128);
    for (size_t i = 2; i < l.normal.size(); i += 3) l.normal[i] = 255;
    l.ao.assign(16, 255);
    l.height.assign(16, 128);
    const std::string path = "mm_test_scan_modulation.mmsc";
    CHECK(scan::writeScanLayer(path, l));
    scan::ScanLayer r;
    std::string err;
    CHECK(scan::readScanLayer(path, r, err));
    std::remove(path.c_str());
    CHECK_NEAR(r.tileMetres, 0.35f, 1e-6f);
    mm::MaterialField f = scan::toField(r);
    scan::toModulation(f, flatRecipe(0.5f), {0.3f, 0.0f, 0.6f});
    float mean = 0;
    for (float v : f.albedo) mean += v;
    CHECK_NEAR(mean / float(f.albedo.size()), 0.5f, 1e-3f);
    CHECK(f.albedo[3] > f.albedo[0]);
    CHECK(f.albedo[3] < 0.5f * 1.6f);
    CHECK_NEAR(f.albedo[0], f.albedo[2], 1e-4f);
    CHECK(f.alpha[1] > 0.5f && f.alpha[0] < 0.5f);
    CHECK_NEAR(f.normal[2], 1.0f, 1e-2f);
}

TEST("Fotoscan: MMSC schreiben/lesen, kaputte Dateien abgelehnt") {
    scan::ScanLayer l;
    l.size = 8;
    l.tileMetres = 2.1f;
    l.normalDirectX = true;
    l.albedo.assign(64 * 3, 7);
    l.rough.assign(64, 9);
    l.normal.assign(64 * 3, 128);
    l.ao.assign(64, 250);
    l.height.assign(64, 3);
    const std::string path = "mm_test_scan.mmsc";
    CHECK(scan::writeScanLayer(path, l));
    scan::ScanLayer r;
    std::string err;
    CHECK(scan::readScanLayer(path, r, err));
    CHECK_EQ(r.size, 8);
    CHECK(r.normalDirectX);
    CHECK_NEAR(r.tileMetres, 2.1, 1e-6);
    CHECK(r.ao == l.ao && r.normal == l.normal && r.height == l.height);
    {  // truncated
        std::ofstream f(path, std::ios::binary | std::ios::trunc);
        f.write("MMSC", 4);
    }
    CHECK(!scan::readScanLayer(path, r, err));
    std::remove(path.c_str());
}

// ---- UI fonts (engine/gfx/font_atlas.*)
#ifndef MM_FONT_DIR
#define MM_FONT_DIR "assets/fonts"
#endif
namespace {
const FontAtlas& uiFonts() {
    static const FontAtlas atlas(MM_FONT_DIR);
    return atlas;
}
}  // namespace

TEST("Schriftatlas: alle drei Schriften aus den Dateien, Distanzfeld mit Innen und Aussen") {
    const FontAtlas& a = uiFonts();
    for (int f = 0; f < FONT_FACES; ++f) CHECK(a.fromFile(FontFace(f)));
    CHECK(a.width() >= 256);
    CHECK(a.height() >= 64);
    CHECK_EQ(a.pixels().size(), size_t(a.width()) * size_t(a.height()));
    int inside = 0, edge = 0;
    for (const uint8_t v : a.pixels()) inside += v > 170, edge += v > 100 && v < 156;
    CHECK(inside > 1000);
    CHECK(edge > 1000);
}

TEST("Schriftatlas: Umlaute, Mittelpunkt und Gedankenstrich vorhanden, Ersatzzeichen fuer Unbekanntes") {
    const FontAtlas& a = uiFonts();
    for (int f = 0; f < FONT_FACES; ++f)
        for (const char32_t c : {U'A', U'z', U'0', U'Ä', U'ö', U'ß', U'·', U'%', U'—'}) CHECK(a.hasGlyph(FontFace(f), c));
    CHECK(!a.hasGlyph(FontFace::Body, U'一'));
    CHECK_NEAR(a.measure(FontFace::Body, "\xE4\xB8\x80", 20), a.measure(FontFace::Body, "?", 20), 1e-4);  // unknown -> '?'
}

TEST("Schriftatlas: Breite waechst mit Text, Groesse und Laufweite; Kerning wirkt") {
    const FontAtlas& a = uiFonts();
    const float w1 = a.measure(FontFace::Body, "Held", 20), w2 = a.measure(FontFace::Body, "Heldin", 20);
    CHECK(w1 > 10);
    CHECK(w2 > w1);
    CHECK_NEAR(a.measure(FontFace::Body, "Held", 40), 2 * w1, 1e-3);
    CHECK_NEAR(a.measure(FontFace::Body, "Held", 20, 0.1f), w1 + 3 * 0.1f * 20, 1e-3);  // n-1 gaps
    CHECK_EQ(a.measure(FontFace::Body, "", 20), 0.0f);
    CHECK(a.measure(FontFace::Bold, "WWWW", 20) > a.measure(FontFace::Bold, "iiii", 20));
    CHECK(a.kerning(FontFace::Body, U'A', U'V') < 0);  // classic kerning pair
    // metrics are proportional to the size and sane
    CHECK(a.capHeight(FontFace::Body, 20) > 10 && a.capHeight(FontFace::Body, 20) < 18);
    CHECK(a.ascent(FontFace::Display, 20) >= a.capHeight(FontFace::Display, 20));
    CHECK(a.lineHeight(FontFace::Body, 20) > a.capHeight(FontFace::Body, 20));
}

TEST("Schriftatlas: Layout setzt Glyphen auf die Grundlinie, Quads im Atlas") {
    const FontAtlas& a = uiFonts();
    int n = 0;
    float right = 0;
    bool ok = true;
    a.layout(FontFace::Bold, "Ab y", 100, 50, 30, 0, [&](const GlyphQuad& q) {
        ++n;
        right = q.x1;
        ok = ok && q.x1 > q.x0 && q.y1 > q.y0 && q.y0 < 50 && q.u0 >= 0 && q.u1 <= 1 && q.v0 >= 0 && q.v1 <= 1 && q.u1 > q.u0;
    });
    CHECK_EQ(n, 3);  // the space has no quad
    CHECK(ok);
    CHECK(right > 100 && right < 100 + a.measure(FontFace::Bold, "Ab y", 30) + 30);
}

TEST("Schriftatlas: Zeilenumbruch an Leerzeichen, langes Wort bleibt ganz") {
    const FontAtlas& a = uiFonts();
    const std::string text = "Die Druckmeisterin schliesst das Dampfschott hinter der Gruppe";
    const float maxW = a.measure(FontFace::Body, "Die Druckmeisterin", 16) + 1;
    const std::vector<std::string> lines = a.wrap(FontFace::Body, text, 16, maxW);
    CHECK(lines.size() >= 3);
    std::string joined;
    for (const std::string& l : lines) {
        CHECK(a.measure(FontFace::Body, l, 16) <= maxW);
        joined += (joined.empty() ? "" : " ") + l;
    }
    CHECK_EQ(joined, text);
    CHECK_EQ(a.wrap(FontFace::Body, "Kesselhallenschott", 16, 5).size(), size_t(1));
}

TEST("Schriftatlas: ohne Schriftdateien die Pixelschrift als Ersatz") {
    const FontAtlas a("/nonexistent-font-dir");
    for (int f = 0; f < FONT_FACES; ++f) CHECK(!a.fromFile(FontFace(f)));
    CHECK(a.hasGlyph(FontFace::Body, U'a'));  // lower case maps to the upper case glyph
    CHECK_NEAR(a.measure(FontFace::Body, "abc", 10), a.measure(FontFace::Body, "ABC", 10), 1e-5);
    CHECK_NEAR(a.measure(FontFace::Body, "AB", 10), 0.6f * 10 * 2, 1e-4);
    int inside = 0;
    for (const uint8_t v : a.pixels()) inside += v > 200;
    CHECK(inside > 100);
}

TEST("Kunststil: Vorgaben A bis H in Reihenfolge, alle Werte im gueltigen Bereich") {
    CHECK_EQ(artStyleCount(), 8);
    const char* keys[] = {"A", "B", "C", "D", "E", "F", "G", "H"};
    CHECK_EQ(int(std::size(keys)), artStyleCount());
    for (int i = 0; i < artStyleCount(); ++i) {
        const ArtStyle& s = artStyle(i);
        CHECK_EQ(std::string(s.key), std::string(keys[i]));
        CHECK_EQ(validateArtStyle(s), std::string());
        CHECK_EQ(findArtStyle(s.key), i);
        CHECK_EQ(findArtStyle(s.name), i);
        CHECK_EQ(findArtStyle(s.alias), i);
    }
}

TEST("Kunststil: A ist das bisherige Standardbild (keine Filter, neutrale Luft und Oberflaechen)") {
    const ArtStyle& a = defaultArtStyle();
    CHECK_EQ(&a, &artStyle(0));
    CHECK(a.tonemapper == Tonemapper::Aces);
    CHECK_EQ(a.exposure, 1.0f);
    CHECK_EQ(a.painterly + a.outline + a.silhouetteGlow + a.shafts + a.grain + a.umberPull, 0.0f);
    CHECK_EQ(a.bloomStrength, 0.08f);
    CHECK_EQ(a.bloomThreshold, 1.3f);
    CHECK_EQ(a.bloomKnee, 0.8f);
    CHECK_EQ(a.saturation, 1.08f);
    CHECK_EQ(a.vignette, 0.35f);
    CHECK(!hasToneCurve(a));
    CHECK_EQ(styledFogDensity(a, -0.5f), 1.0f);
    CHECK_EQ(styledFogDensity(a, 0.1f), 1.0f);
    CHECK_EQ(styledFogDensity(a, 0.9f), 1.0f);
    CHECK_EQ(a.haze, 1.0f);
    CHECK_EQ(a.hazeAdd, 0.0f);
    CHECK(a.cloudCoverage < 0);
    CHECK_EQ(a.ambient, 1.0f);
    CHECK_EQ(a.albedoDetail, 1.0f);
    CHECK_EQ(a.normalStrength, 1.0f);
    CHECK_EQ(a.roughnessBias, 0.0f);
    CHECK_EQ(a.rim + a.edgeWear + a.skyHorizonGlow, 0.0f);
    CHECK_EQ(a.skySaturation, 1.0f);
}

TEST("Kunststil: nur C und F malen und ziehen Konturen, D ist C ohne Filter") {
    for (int i = 0; i < artStyleCount(); ++i) {
        const ArtStyle& s = artStyle(i);
        const bool filtered = s.painterly > 0 || s.outline > 0 || s.silhouetteGlow > 0;
        CHECK_EQ(filtered, i == findArtStyle("konzept") || i == findArtStyle("aetherhaven"));
    }
    const ArtStyle& c = artStyle(findArtStyle("C"));
    const ArtStyle& d = artStyle(findArtStyle("D"));
    CHECK(hasToneCurve(c));
    CHECK(d.fogDensityDay > 0.5f && d.fogDensityDay <= c.fogDensityDay);
    CHECK_EQ(d.cloudCoverage, c.cloudCoverage);
    CHECK(d.shafts > 0);
}

TEST("Kunststil: Suche ohne Gross-/Kleinschreibung, Index laeuft im Kreis") {
    CHECK_EQ(findArtStyle("c"), 2);
    CHECK_EQ(findArtStyle("KONZEPT"), 2);
    CHECK_EQ(findArtStyle("Standard"), 0);
    CHECK_EQ(findArtStyle("stylized pbr"), 1);
    CHECK_EQ(findArtStyle("Z"), -1);
    CHECK_EQ(findArtStyle(""), -1);
    CHECK_EQ(&artStyle(artStyleCount()), &artStyle(0));
    CHECK_EQ(&artStyle(-1), &artStyle(artStyleCount() - 1));
}

TEST("Kunststil: Bereichspruefung meldet Ausreisser, NaN und fehlende Namen") {
    ArtStyle s;
    s.exposure = std::nanf("");
    CHECK(validateArtStyle(s).find("exposure") != std::string::npos);
    s = ArtStyle{};
    s.bloomKnee = s.bloomThreshold + 0.1f;
    CHECK(validateArtStyle(s).find("bloomKnee") != std::string::npos);
    s = ArtStyle{};
    s.splitHigh = s.splitLow;
    CHECK(validateArtStyle(s).find("splitHigh") != std::string::npos);
    s = ArtStyle{};
    s.cloudCoverage = 1.5f;
    CHECK(validateArtStyle(s).find("cloudCoverage") != std::string::npos);
    s = ArtStyle{};
    s.name = "";
    CHECK(!validateArtStyle(s).empty());
}

TEST("Kunststil: Konzept-Nebel bei Tag dichter als bei Nacht, stetig dazwischen") {
    const ArtStyle& c = artStyle(findArtStyle("konzept"));
    CHECK_NEAR(styledFogDensity(c, 0.6f), 2.6, 1e-6);
    CHECK_NEAR(styledFogDensity(c, -0.4f), 1.6, 1e-6);
    float previous = styledFogDensity(c, -0.1f);
    for (float y = -0.09f; y < 0.3f; y += 0.01f) {
        const float density = styledFogDensity(c, y);
        CHECK(density >= previous);
        previous = density;
    }
}

TEST("Kunststil: Uniform-Block in std140-Lage, Tonkurve nur wenn noetig") {
    CHECK_EQ(offsetof(StyleUbo, rimPower), size_t(12));
    CHECK_EQ(offsetof(StyleUbo, glowColour), size_t(16));
    CHECK_EQ(offsetof(StyleUbo, umberPull), size_t(140));
    CHECK_EQ(offsetof(StyleUbo, albedoDetail), size_t(144));
    CHECK_EQ(offsetof(StyleUbo, splitLow), size_t(208));
    CHECK_EQ(offsetof(StyleUbo, tonemapper), size_t(216));
    const StyleUbo a = styleUniforms(artStyle(0));
    CHECK_EQ(a.toneCurve, 0);
    CHECK_EQ(a.tonemapper, 0);
    CHECK_EQ(a.bloomThreshold, 1.3f);
    CHECK(a.edgeCurvatureStart < a.edgeCurvatureFull);
    CHECK_EQ(styleUniforms(artStyle(2)).toneCurve, 1);
    CHECK_EQ(styleUniforms(artStyle(1)).tonemapper, int(Tonemapper::Filmic));
}

TEST("Oberflaechenrahmen: orthonormal und stetig ausserhalb des Pols") {
    constexpr int SAMPLES = 2000;
    constexpr float GOLDEN_ANGLE = 2.39996323f;
    constexpr float POLE_CAP_Y = 0.98f;
    constexpr float STEP = 1e-3f;
    constexpr float MAX_FRAME_CHANGE_PER_STEP = 40.0f * STEP;
    for (int i = 0; i < SAMPLES; ++i) {
        const float y = 1.0f - 2.0f * (float(i) + 0.5f) / float(SAMPLES);
        if (y > POLE_CAP_Y) continue;
        const float radius = std::sqrt(1.0f - y * y), angle = GOLDEN_ANGLE * float(i);
        const Vec3 n{radius * std::cos(angle), y, radius * std::sin(angle)};
        const SurfaceFrame frame = surfaceFrameFromNormal(n);
        CHECK_NEAR(dot(frame.tangent, frame.tangent), 1.0, 1e-4);
        CHECK_NEAR(dot(frame.bitangent, frame.bitangent), 1.0, 1e-4);
        CHECK_NEAR(dot(frame.tangent, frame.bitangent), 0.0, 1e-4);
        CHECK_NEAR(dot(frame.tangent, n), 0.0, 1e-4);
        CHECK_NEAR(dot(frame.bitangent, n), 0.0, 1e-4);
        const SurfaceFrame nearby = surfaceFrameFromNormal(normalize(n + frame.tangent * STEP));
        CHECK(length(nearby.tangent - frame.tangent) < MAX_FRAME_CHANGE_PER_STEP);
        CHECK(length(nearby.bitangent - frame.bitangent) < MAX_FRAME_CHANGE_PER_STEP);
    }
}

TEST("Vereinfachung mit Herkunft: Vertices bleiben auf ihren Eingabepunkten") {
    constexpr int GRID = 12;
    constexpr float CELL = 0.1f;
    std::vector<Vec3> input;
    std::vector<uint32_t> indices;
    for (int z = 0; z <= GRID; ++z)
        for (int x = 0; x <= GRID; ++x) input.push_back({float(x) * CELL, 0.002f * std::sin(float(x * z)), float(z) * CELL});
    for (uint32_t z = 0; z < GRID; ++z)
        for (uint32_t x = 0; x < GRID; ++x) {
            const uint32_t corner = z * (GRID + 1) + x, row = GRID + 1;
            indices.insert(indices.end(), {corner, corner + row, corner + 1, corner + 1, corner + row, corner + row + 1});
        }
    std::vector<Vec3> simplified = input;
    std::vector<uint32_t> origin;
    const size_t trianglesBefore = indices.size() / 3;
    simplifyMesh(simplified, indices, 0.01f, 0, &origin);
    CHECK(indices.size() / 3 < trianglesBefore);
    CHECK_EQ(origin.size(), simplified.size());
    for (size_t i = 0; i < simplified.size(); ++i) CHECK(length(simplified[i] - input[origin[i]]) == 0.0f);
}

TEST("GLB-Loader: laedt binaeres glTF 2.0 inklusive Skinning-Gewichte") {
    std::vector<uint8_t> bin;
    auto pushBytes = [&](const void* ptr, size_t n) {
        const auto* b = static_cast<const uint8_t*>(ptr);
        bin.insert(bin.end(), b, b + n);
    };
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const float norm[9] = {0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float uv[6] = {0, 0, 1, 0, 0, 1};
    const uint8_t jnt[12] = {2, 5, 0, 0, 2, 0, 0, 0, 5, 0, 0, 0};
    const float wgt[12] = {0.75f, 0.25f, 0, 0, 1.0f, 0, 0, 0, 1.0f, 0, 0, 0};
    const uint16_t idx[4] = {0, 1, 2, 0};
    const size_t posOff = bin.size();
    pushBytes(pos, sizeof(pos));
    const size_t normOff = bin.size();
    pushBytes(norm, sizeof(norm));
    const size_t uvOff = bin.size();
    pushBytes(uv, sizeof(uv));
    const size_t jntOff = bin.size();
    pushBytes(jnt, sizeof(jnt));
    const size_t wgtOff = bin.size();
    pushBytes(wgt, sizeof(wgt));
    const size_t idxOff = bin.size();
    pushBytes(idx, sizeof(idx));

    std::ostringstream js;
    js << "{\"asset\":{\"version\":\"2.0\"},\"bufferViews\":["
       << "{\"buffer\":0,\"byteOffset\":" << posOff << ",\"byteLength\":36},"
       << "{\"buffer\":0,\"byteOffset\":" << normOff << ",\"byteLength\":36},"
       << "{\"buffer\":0,\"byteOffset\":" << uvOff << ",\"byteLength\":24},"
       << "{\"buffer\":0,\"byteOffset\":" << jntOff << ",\"byteLength\":12},"
       << "{\"buffer\":0,\"byteOffset\":" << wgtOff << ",\"byteLength\":48},"
       << "{\"buffer\":0,\"byteOffset\":" << idxOff << ",\"byteLength\":6}"
       << "],\"accessors\":["
       << "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
       << "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
       << "{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"},"
       << "{\"bufferView\":3,\"componentType\":5121,\"count\":3,\"type\":\"VEC4\"},"
       << "{\"bufferView\":4,\"componentType\":5126,\"count\":3,\"type\":\"VEC4\"},"
       << "{\"bufferView\":5,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}"
       << "],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2,\"JOINTS_0\":3,\"WEIGHTS_0\":4},\"indices\":5}]}]}";
    std::string jsonStr = js.str();
    while (jsonStr.size() % 4 != 0) jsonStr.push_back(' ');

    std::vector<uint8_t> glb;
    auto pushU32 = [&](uint32_t v) {
        const uint8_t* b = reinterpret_cast<const uint8_t*>(&v);
        glb.insert(glb.end(), b, b + 4);
    };
    const uint32_t total = uint32_t(12 + 8 + jsonStr.size() + 8 + bin.size());
    pushU32(0x46546C67u);
    pushU32(2u);
    pushU32(total);
    pushU32(uint32_t(jsonStr.size()));
    pushU32(0x4E4F534Au);
    glb.insert(glb.end(), jsonStr.begin(), jsonStr.end());
    pushU32(uint32_t(bin.size()));
    pushU32(0x004E4942u);
    glb.insert(glb.end(), bin.begin(), bin.end());

    MeshData out;
    std::string err;
    CHECK(parseGlb(glb.data(), glb.size(), out, &err));
    CHECK_EQ(out.vertices.size(), size_t(3));
    CHECK_EQ(out.indices.size(), size_t(3));
    CHECK_EQ(out.skin.size(), size_t(3));
    CHECK_NEAR(out.vertices[1].px, 1.0f, 1e-5);
    CHECK_NEAR(out.vertices[2].v, 1.0f, 1e-5);
    CHECK_EQ(int(out.skin[0].bone[0]), 2);
    CHECK_EQ(int(out.skin[0].bone[1]), 5);
    CHECK(std::abs(int(out.skin[0].weight[0]) - 191) <= 1);
    CHECK(std::abs(int(out.skin[0].weight[1]) - 64) <= 1);

    glb[0] = 0;
    CHECK(!parseGlb(glb.data(), glb.size(), out, &err));
}

TEST("GLB-Loader: laedt Multi-Material-GLB mit Knotentransformationen, Farben und Skinning") {
    namespace fs = std::filesystem;
    auto findAsset = [](const char* rel) -> std::string {
        for (const fs::path& base : {fs::path("assets"), fs::path("..") / "assets"}) {
            const fs::path p = base / rel;
            std::error_code ec;
            if (fs::is_regular_file(p, ec)) return p.string();
        }
#ifdef MM_SOURCE_ASSET_DIR
        {
            const fs::path p = fs::path(MM_SOURCE_ASSET_DIR) / rel;
            std::error_code ec;
            if (fs::is_regular_file(p, ec)) return p.string();
        }
#endif
        return {};
    };
    const std::string catPath = findAsset("models/city/grand_cathedral.glb");
    CHECK(!catPath.empty());
    std::vector<GlbPrimitive> cityPrims;
    std::string err;
    CHECK(loadGlbPrimitives(catPath, cityPrims, &err));
    CHECK(cityPrims.size() >= 3);
    for (const GlbPrimitive& gp : cityPrims) {
        CHECK(!gp.materialName.empty());
        CHECK(!gp.mesh.vertices.empty() && !gp.mesh.indices.empty());
        CHECK_EQ(gp.mesh.indices.size() % 3, size_t(0));
        for (uint32_t i : gp.mesh.indices) CHECK(i < gp.mesh.vertices.size());
        for (const MeshVertex& v : gp.mesh.vertices) CHECK(std::isfinite(v.px) && std::isfinite(v.py) && std::isfinite(v.pz));
    }

    const std::string heroPath = findAsset("models/characters/bollwerk_m.glb");
    CHECK(!heroPath.empty());
    std::vector<GlbPrimitive> heroPrims;
    CHECK(loadGlbPrimitives(heroPath, heroPrims, &err));
    CHECK(heroPrims.size() >= 3);
    for (const GlbPrimitive& gp : heroPrims) {
        CHECK(!gp.materialName.empty());
        CHECK_EQ(gp.mesh.skin.size(), gp.mesh.vertices.size());
        for (const SkinInfluence& s : gp.mesh.skin) {
            int sum = 0;
            for (int k = 0; k < 4; ++k) {
                CHECK(s.bone[k] < 19);
                sum += s.weight[k];
            }
            CHECK_EQ(sum, 255);
        }
    }
}

namespace {
void appendQuad(MeshData& m, Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
    const Vec3 n = normalize(cross(b - a, c - a));
    const uint32_t i0 = m.vertex(a, n, 0, 0);
    const uint32_t i1 = m.vertex(b, n, 1, 0);
    const uint32_t i2 = m.vertex(c, n, 1, 1);
    const uint32_t i3 = m.vertex(d, n, 0, 1);
    m.indices.push_back(i0);
    m.indices.push_back(i1);
    m.indices.push_back(i2);
    m.indices.push_back(i0);
    m.indices.push_back(i2);
    m.indices.push_back(i3);
}

void appendBox(MeshData& m, Vec3 mn, Vec3 mx) {
    appendQuad(m, {mn.x, mx.y, mn.z}, {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}, {mx.x, mx.y, mn.z});
    appendQuad(m, {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z});
    appendQuad(m, {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z});
    appendQuad(m, {mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z});
    appendQuad(m, {mx.x, mn.y, mx.z}, {mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z});
    appendQuad(m, {mn.x, mn.y, mn.z}, {mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, {mn.x, mx.y, mn.z});
}
}

TEST("MeshCollision: Decken blockieren nicht seitlich, hohe Waende druecken sauber, Stufen und Hallentreppe begehbar") {
    {
        MeshData mesh;
        appendQuad(mesh, {-2.0f, 1.5f, -2.0f}, {2.0f, 1.5f, -2.0f}, {2.0f, 1.5f, 2.0f}, {-2.0f, 1.5f, 2.0f});
        MeshCollisionBvh bvh;
        bvh.addMesh(mesh, Mat4{});
        bvh.build();
        const Vec3 res = bvh.resolveCapsule({0.0f, 0.0f, 0.0f}, 0.38f, 1.8f);
        CHECK_NEAR(res.x, 0.0f, 1e-4);
        CHECK_NEAR(res.z, 0.0f, 1e-4);
    }
    {
        MeshData mesh;
        appendQuad(mesh, {-3.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}, {3.0f, 4.0f, 0.0f}, {-3.0f, 4.0f, 0.0f});
        MeshCollisionBvh bvh;
        bvh.addMesh(mesh, Mat4{});
        bvh.build();
        for (float feetY : {0.0f, 1.2f, 2.5f}) {
            const Vec3 res = bvh.resolveCapsule({0.0f, feetY, 0.15f}, 0.38f, 1.8f);
            CHECK(res.z >= 0.37f);
            CHECK_NEAR(res.x, 0.0f, 1e-3);
        }
    }
    {
        MeshData mesh;
        appendBox(mesh, {-1.0f, 0.0f, -1.0f}, {1.0f, 0.45f, 1.0f});
        MeshCollisionBvh lowBvh;
        lowBvh.addMesh(mesh, Mat4{});
        lowBvh.build();
        const Vec3 lowRes = lowBvh.resolveCapsule({0.0f, 0.0f, 1.15f}, 0.38f, 1.8f);
        CHECK_NEAR(lowRes.z, 1.15f, 1e-3);

        MeshData tall;
        appendBox(tall, {-1.0f, 0.0f, -1.0f}, {1.0f, 0.85f, 1.0f});
        MeshCollisionBvh tallBvh;
        tallBvh.addMesh(tall, Mat4{});
        tallBvh.build();
        const Vec3 tallRes = tallBvh.resolveCapsule({0.0f, 0.0f, 1.15f}, 0.38f, 1.8f);
        CHECK(tallRes.z >= 1.37f);
    }
    {
        MeshData mesh;
        appendQuad(mesh, {-2.0f, 2.0f, -2.0f}, {-2.0f, 2.0f, -0.05f}, {2.0f, 2.0f, -0.05f}, {2.0f, 2.0f, -2.0f});
        appendQuad(mesh, {-2.0f, 2.0f, 0.05f}, {-2.0f, 2.0f, 2.0f}, {2.0f, 2.0f, 2.0f}, {2.0f, 2.0f, 0.05f});
        appendQuad(mesh, {-2.0f, 0.0f, -4.0f}, {-2.0f, 0.0f, 4.0f}, {2.0f, 0.0f, 4.0f}, {2.0f, 0.0f, -4.0f});
        MeshCollisionBvh bvh;
        bvh.addMesh(mesh, Mat4{});
        bvh.build();
        float hSeam = 0.0f;
        CHECK(bvh.supportHeight(0.0f, 0.0f, 2.0f, 0.55f, 0.18f, hSeam));
        CHECK_NEAR(hSeam, 2.0f, 1e-3);
        float hDrop = 0.0f;
        CHECK(bvh.supportHeight(0.0f, 2.30f, 2.0f, 0.55f, 0.18f, hDrop));
        CHECK_NEAR(hDrop, 0.0f, 1e-3);
    }
    {
        MeshData ramp;
        appendQuad(ramp, {-1.0f, 0.0f, 0.0f}, {-1.0f, 4.0f, 2.6f}, {1.0f, 4.0f, 2.6f}, {1.0f, 0.0f, 0.0f});
        MeshCollisionBvh bvh;
        bvh.addMesh(ramp, Mat4{});
        bvh.build();
        float hy = 0.0f;
        Vec3 n{};
        CHECK(bvh.groundHeight(0.0f, 1.3f, 2.0f, 0.55f, hy, &n));
        CHECK_NEAR(hy, 2.0f, 1e-2);
        CHECK(n.y >= 0.50f);
        const Vec3 res = bvh.resolveCapsule({0.0f, 2.0f, 1.3f}, 0.38f, 1.8f);
        CHECK_NEAR(res.z, 1.3f, 1e-3);
    }
}

TEST("Kamera: Hausdach schnappt nicht hoch, Tuerdurchgang, Innenwand, Decke und sanftes Ausfahren") {
    MeshData house;
    appendBox(house, {-6.0f, -0.4f, -8.0f}, {6.0f, 0.0f, 6.0f});
    appendBox(house, {-4.0f, 3.4f, -6.0f}, {4.0f, 3.8f, 0.0f});
    appendBox(house, {-4.0f, 0.0f, -6.4f}, {4.0f, 3.4f, -6.0f});
    appendBox(house, {-4.4f, 0.0f, -6.4f}, {-4.0f, 3.4f, 0.0f});
    appendBox(house, {4.0f, 0.0f, -6.4f}, {4.4f, 3.4f, 0.0f});
    appendBox(house, {-4.0f, 0.0f, -0.4f}, {-0.7f, 3.4f, 0.0f});
    appendBox(house, {0.7f, 0.0f, -0.4f}, {4.0f, 3.4f, 0.0f});
    appendBox(house, {-0.7f, 2.7f, -0.4f}, {0.7f, 3.4f, 0.0f});
    MeshCollisionBvh bvh;
    bvh.addMesh(house, Mat4{});
    bvh.build();

    {
        CameraCollisionState st;
        const Vec3 anchor{0.0f, 1.55f, -3.0f};
        const CameraCollisionResult res = resolveAuthoredCamera(bvh, anchor, anchor, {0.0f, 0.25f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0.55f, 4.6f, 0.016f, st);
        CHECK(res.eye.y < 3.4f);
        CHECK(res.eye.y > 0.25f);
    }
    {
        CameraCollisionState st;
        const Vec3 anchor{0.55f, 1.55f, -0.2f};
        const CameraCollisionResult doorRes = resolveAuthoredCamera(bvh, anchor, anchor, {0.0f, 0.1f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0.55f, 4.6f, 0.016f, st);
        CHECK(doorRes.pivot.x < 0.7f);

        const Vec3 insideAnchor{2.0f, 1.55f, -1.8f};
        const CameraCollisionResult roomRes = resolveAuthoredCamera(bvh, insideAnchor, insideAnchor, {0.0f, 0.1f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0.55f, 4.6f, 0.016f, st);
        CHECK(roomRes.eye.z < -0.4f);
    }
    {
        CameraCollisionState st;
        const Vec3 nearWall{0.0f, 1.55f, -5.60f};
        const CameraCollisionResult res = resolveAuthoredCamera(bvh, nearWall, nearWall, {0.0f, 0.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, 0.55f, 4.6f, 0.016f, st);
        CHECK(res.eye.z > -6.0f);
        CHECK(res.reach < 0.40f);
    }
    {
        CameraCollisionState st;
        const Vec3 anchor{0.0f, 1.55f, -3.0f};
        const CameraCollisionResult high = resolveAuthoredCamera(bvh, anchor, anchor, {0.0f, 0.85f, 0.52f}, {1.0f, 0.0f, 0.0f}, 0.55f, 4.6f, 0.016f, st);
        CHECK(high.eye.y <= 3.4f - 0.10f);
        const CameraCollisionResult low = resolveAuthoredCamera(bvh, anchor, anchor, {0.0f, -0.65f, 0.75f}, {1.0f, 0.0f, 0.0f}, 0.55f, 4.6f, 0.016f, st);
        CHECK(low.eye.y >= 0.25f);
        CHECK(low.eye.y < 3.4f);
    }
    {
        CameraCollisionState st;
        const Vec3 outside{0.0f, 1.55f, 3.0f};
        const CameraCollisionResult r0 = resolveAuthoredCamera(bvh, outside, outside, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0.0f, 4.6f, 0.016f, st);
        CHECK_NEAR(r0.reach, 4.6f, 1e-3);
        const Vec3 facingWall{2.0f, 1.55f, -1.6f};
        const CameraCollisionResult r1 = resolveAuthoredCamera(bvh, facingWall, facingWall, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0.0f, 4.6f, 0.016f, st);
        CHECK(r1.reach < 1.1f);
        CHECK(r1.wallBetween);
        CameraCollisionState beyond;
        CameraCollisionConfig throughWalls;
        throughWalls.passesWalls = true;
        const CameraCollisionResult far = resolveAuthoredCamera(bvh, facingWall, facingWall, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0.0f, 4.6f, 0.016f, beyond, throughWalls);
        CHECK_NEAR(far.reach, 4.6f, 1e-3);
        CHECK(far.wallBetween);
        const CameraCollisionResult r2 = resolveAuthoredCamera(bvh, facingWall, facingWall, {0.0f, 0.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, 0.0f, 4.6f, 0.05f, st);
        CHECK(r2.reach > r1.reach);
        CHECK(r2.reach < 4.3f);
    }
    {
        CameraCollisionState st;
        const Vec3 anchor{2.0f, 1.55f, -1.5f};
        const Vec3 lagged{2.0f, 1.55f, 1.5f};
        const CameraCollisionResult res = resolveAuthoredCamera(bvh, anchor, lagged, {0.0f, 0.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, 0.0f, 2.0f, 0.016f, st);
        CHECK(res.focus.z < -0.4f);
        CHECK(res.eye.z < -0.4f);
    }
}

namespace {
mm::Skeleton clipTestSkeleton() {
    mm::Skeleton s;
    const int root = s.add("root", -1, {0, 1, 0});
    s.add("arm", root, {0, 0.5f, 0});
    return s;
}
mm::AnimClip twoFrameClip(bool loop) {
    mm::AnimClip c;
    c.name = "schwenk";
    c.fps = 10;
    c.loop = loop;
    c.frames = 2;
    c.bones = 2;
    c.root = {{0, 0, 0}, {0, 0.2f, 0}};
    c.rotation = {Quat{}, Quat{}, Quat{}, Quat::axisAngle({1, 0, 0}, 1.0f)};
    c.events = {{"hit", 0.05f}};
    return c;
}
float angleOf(const Quat& q) { return 2.0f * std::acos(std::clamp(std::abs(q.w), 0.0f, 1.0f)); }
}  // namespace

TEST("Clips: Datei hin und zurueck, Spuren nach Knochennamen") {
    const mm::Skeleton skel = clipTestSkeleton();
    const std::vector<std::string> names = {"arm", "root"};
    mm::AnimClip c = twoFrameClip(false);
    c.rotation = {Quat::axisAngle({0, 1, 0}, 0.3f), Quat{}, Quat::axisAngle({0, 1, 0}, 0.6f), Quat{}};
    const auto set = mm::parseClipSet(mm::serializeClipSet(names, std::span<const mm::AnimClip>(&c, 1)), skel);
    CHECK(set.has_value());
    if (!set) return;
    const mm::AnimClip* got = set->find("schwenk");
    CHECK(got != nullptr);
    if (!got) return;
    CHECK_EQ(got->frames, 2);
    CHECK_NEAR(got->event("hit", -1), 0.05f, 1e-6f);
    CHECK_NEAR(got->event("fehlt", -1), -1.0f, 1e-6f);
    CHECK_NEAR(angleOf(got->rotation[1]), 0.3f, 1e-4f);
    CHECK_NEAR(angleOf(got->rotation[0]), 0.0f, 1e-4f);
    std::vector<uint8_t> broken = mm::serializeClipSet(names, std::span<const mm::AnimClip>(&c, 1));
    broken.pop_back();
    CHECK(!mm::parseClipSet(broken, skel).has_value());
}

TEST("Clips: Abtasten interpoliert und Schleifen laufen nahtlos um") {
    mm::Pose p(2);
    const mm::AnimClip once = twoFrameClip(false);
    mm::sampleClip(once, 0.05f, p);
    CHECK_NEAR(angleOf(p.rotation[1]), 0.5f, 1e-3f);
    CHECK_NEAR(p.rootOffset.y, 0.1f, 1e-5f);
    mm::sampleClip(once, 5.0f, p);
    CHECK_NEAR(angleOf(p.rotation[1]), 1.0f, 1e-3f);
    const mm::AnimClip loop = twoFrameClip(true);
    CHECK_NEAR(loop.duration(), 0.2f, 1e-6f);
    mm::sampleClip(loop, 0.15f, p);
    CHECK_NEAR(angleOf(p.rotation[1]), 0.5f, 1e-3f);
    mm::Pose a(2), b(2);
    mm::sampleClip(loop, 0.1999f, a);
    mm::sampleClip(loop, 0.2001f, b);
    CHECK(angleOf(a.rotation[1].conjugate() * b.rotation[1]) < 0.01f);
}

TEST("Clips: Mischraum, Ueberblendung, Zeitverzerrung und additive Ebene") {
    const float th[] = {0.0f, 2.0f, 6.0f};
    const mm::BlendPair p = mm::blendSpace1D(th, 4.0f);
    CHECK_EQ(p.lower, 1);
    CHECK_EQ(p.upper, 2);
    CHECK_NEAR(p.t, 0.5f, 1e-6f);
    CHECK_EQ(mm::blendSpace1D(th, 9.0f).lower, 2);
    CHECK_EQ(mm::blendSpace1D(th, -1.0f).upper, 0);
    CHECK_NEAR(mm::crossFadeWeight(0.0f, 0.2f), 0.0f, 1e-6f);
    CHECK_NEAR(mm::crossFadeWeight(0.1f, 0.2f), 0.5f, 1e-6f);
    CHECK_NEAR(mm::crossFadeWeight(0.3f, 0.2f), 1.0f, 1e-6f);
    const Vec2 keys[] = {{0, 0}, {0.25f, 0.2f}, {0.6f, 0.9f}};
    CHECK_NEAR(mm::warpTime(keys, 0.25f), 0.2f, 1e-6f);
    CHECK_NEAR(mm::warpTime(keys, 0.425f), 0.55f, 1e-5f);
    CHECK_NEAR(mm::warpTime(keys, 1.0f), 0.9f, 1e-6f);
    mm::Pose base(2), add(2), ref(2);
    base.rotation[1] = Quat::axisAngle({0, 1, 0}, 0.4f);
    ref.rotation[1] = Quat::axisAngle({1, 0, 0}, 0.2f);
    add.rotation[1] = Quat::axisAngle({1, 0, 0}, 0.5f);
    mm::addAdditive(base, ref, ref, 1.0f);
    CHECK_NEAR(angleOf(base.rotation[1]), 0.4f, 1e-4f);
    mm::Pose flat(2);
    mm::addAdditive(flat, add, ref, 0.5f);
    CHECK_NEAR(angleOf(flat.rotation[1]), 0.15f, 1e-4f);
    const float mask[] = {0.0f, 1.0f};
    mm::Pose a(2), b(2);
    b.rotation[0] = b.rotation[1] = Quat::axisAngle({0, 0, 1}, 1.0f);
    mm::blendInto(a, b, mask, 0.5f);
    CHECK_NEAR(angleOf(a.rotation[0]), 0.0f, 1e-5f);
    CHECK_NEAR(angleOf(a.rotation[1]), 0.5f, 1e-4f);
}

TEST("Zeichenreihenfolge: Radixsortierung ordnet nach Schluessel und bleibt stabil") {
    struct Entry {
        uint64_t key = 0;
        uint32_t index = 0;
    };
    std::vector<Entry> entries, scratch;
    for (uint32_t i = 0; i < 5000; ++i) entries.push_back({uint64_t(hash2(7, int32_t(i), 0) % 97) << 40 | uint64_t(hash2(7, int32_t(i), 1) % 5), i});
    std::vector<Entry> expected = entries;
    std::stable_sort(expected.begin(), expected.end(), [](const Entry& a, const Entry& b) { return a.key < b.key; });
    sortByKey(entries, scratch);
    CHECK(entries.size() == expected.size());
    bool same = true;
    for (size_t i = 0; i < entries.size(); ++i) same = same && entries[i].key == expected[i].key && entries[i].index == expected[i].index;
    CHECK(same);
    entries.clear();
    sortByKey(entries, scratch);
    CHECK(entries.empty());
}

TEST("Detailstufen: Ueberblendung verteilt jeden Bildpunkt auf genau eine Stufe") {
    CHECK_NEAR(lodPresence(10.0f, 50.0f, 5.0f), 1.0, 1e-6);
    CHECK_NEAR(lodPresence(47.5f, 50.0f, 5.0f), 0.5, 1e-6);
    CHECK_NEAR(lodPresence(60.0f, 50.0f, 5.0f), 0.0, 1e-6);
    CHECK(fadeOut(1.0f) == FADE_SOLID);
    CHECK(fadeIn(0.0f) == FADE_SOLID);
    for (const float presence : {0.001f, 0.25f, 0.5f, 0.75f, 0.999f}) {
        const uint8_t leaving = fadeOut(presence), arriving = fadeIn(presence);
        CHECK(leaving > FADE_SOLID);
        CHECK(leaving < FADE_FULL);
        CHECK((arriving & FADE_INVERSE) != 0);
        CHECK((arriving & FADE_FULL) == leaving);
    }
}

TEST("Netzhuelle: halbe Ausdehnung umschliesst alle Punkte um die Mitte") {
    MeshData mesh;
    for (const Vec3 p : {Vec3{-1, 0, 2}, Vec3{3, 1, 2}, Vec3{0, -4, 5}}) {
        MeshVertex v{};
        v.px = p.x;
        v.py = p.y;
        v.pz = p.z;
        mesh.vertices.push_back(v);
    }
    const Vec3 half = mesh.halfExtent({1, 0, 3});
    CHECK_NEAR(half.x, 2.0, 1e-6);
    CHECK_NEAR(half.y, 4.0, 1e-6);
    CHECK_NEAR(half.z, 2.0, 1e-6);
}

namespace {
void addQuad(MeshData& mesh, Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
    const uint32_t first = uint32_t(mesh.vertices.size());
    for (const Vec3 p : {a, b, c, d}) {
        MeshVertex v{};
        v.px = p.x;
        v.py = p.y;
        v.pz = p.z;
        mesh.vertices.push_back(v);
    }
    for (const uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) mesh.indices.push_back(first + k);
}
float towards(const Vec4& field, Vec3 n) { return field.w + dot(field.xyz(), n); }
}  // namespace

TEST("Streulicht: freies Feld sieht den ganzen Himmel, eine Mauer nimmt Himmel und wirft Sonne zurueck") {
    MeshData ground;
    addQuad(ground, {-200, 0, -200}, {-200, 0, 200}, {200, 0, 200}, {200, 0, -200});
    MeshCollisionBvh open;
    open.addMesh(ground, Mat4{});
    open.build();
    std::array<Vec3, BOUNCE_SUNS> suns{};
    suns[0] = normalize(Vec3{-1, 1, 0});
    suns[1] = normalize(Vec3{1, 1, 0});
    suns[2] = {0, -1, 0};
    const LampGrid dark;
    const BounceColumn free = bakeBounceColumn(open, dark, suns, 0, 0, 0);
    CHECK_NEAR(towards(free.sky[1], {0, 1, 0}), 1.0, 0.02);

    MeshData wall = ground;
    addQuad(wall, {3, 0, -40}, {3, 30, -40}, {3, 30, 40}, {3, 0, 40});
    MeshCollisionBvh street;
    street.addMesh(wall, Mat4{});
    street.build();
    const BounceColumn beside = bakeBounceColumn(street, dark, suns, 0, 0, 0);
    CHECK(towards(beside.sky[1], {1, 0, 0}) < towards(free.sky[1], {1, 0, 0}) - 0.2f);
    const float facingSunlitWall = towards(beside.suns[1], {1, 0, 0});
    const float facingShadedWall = towards(beside.suns[size_t(BOUNCE_LAYERS) + 1], {1, 0, 0});
    CHECK(facingSunlitWall > facingShadedWall + 0.02f);
    CHECK_NEAR(beside.suns[size_t(BOUNCE_LAYERS) * 2 + 1].w, 0.0, 1e-6);
}

TEST("Streulicht: Lampenraster liefert dasselbe Licht wie alle Lampen zusammen") {
    std::vector<PointLight> lamps;
    for (int i = 0; i < 60; ++i) {
        PointLight l;
        l.pos = {float(hash2(3, i, 0) % 120), 3.0f, float(hash2(3, i, 1) % 120)};
        l.radius = 6.0f + float(hash2(3, i, 2) % 12);
        lamps.push_back(l);
    }
    const LampGrid grid(lamps);
    for (int k = 0; k < 40; ++k) {
        const Vec3 at{float(hash2(5, k, 0) % 120), 0.0f, float(hash2(5, k, 1) % 120)};
        Vec3 all{0, 0, 0};
        for (const PointLight& l : lamps) all = all + LampGrid({l}).arriving(at, {0, 1, 0});
        CHECK_NEAR(grid.arriving(at, {0, 1, 0}).x, all.x, 1e-3);
    }
    CHECK_NEAR(grid.arriving({-500, 0, -500}, {0, 1, 0}).x, 0.0, 1e-6);
    CHECK_NEAR(LampGrid().arriving({0, 0, 0}, {0, 1, 0}).x, 0.0, 1e-6);
}

TEST("Funken: volles Gefecht zeigt weniger, kraeftigere Funken und haelt die Sicht auf den Helden frei") {
    using namespace game;
    CHECK_NEAR(sparkShare(0), 1.0, 1e-6);
    CHECK_NEAR(sparkShare(100), 1.0, 1e-6);
    CHECK(sparkShare(1000) < 0.5f);
    CHECK(sparkShare(100000) >= FEWEST_SPARK_SHARE);
    CHECK_NEAR(sparkVisibility(0.99f, 1.0f), 1.0, 1e-6);
    CHECK_NEAR(sparkVisibility(0.1f, 0.4f), 1.0, 1e-6);
    CHECK_NEAR(sparkVisibility(0.9f, 0.4f), 0.0, 1e-6);
    CHECK(sparkBoldness(0.4f) > 1.0f);
    CHECK(sparkBoldness(0.01f) <= BOLDEST_SPARK);
    const Vec3 eye{0, 2, 10}, hero{0, 1, 0};
    CHECK(smokeVisibility({0, 1.5f, 5}, eye, hero) < 0.35f);
    CHECK_NEAR(smokeVisibility({0, 1, -4}, eye, hero), 1.0, 1e-6);
    CHECK_NEAR(smokeVisibility({6, 1.5f, 5}, eye, hero), 1.0, 1e-6);
}
