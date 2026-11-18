// Hard-surface modeling kit (engine/render/hardsurface): closed, outward-facing meshes with hard creases.
#include <cmath>
#include <map>
#include <utility>

#include "engine/render/hardsurface.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {

// every edge of a closed surface is used once in each direction (positions welded)
bool watertight(const hs::Soup& s) {
    std::map<std::tuple<long, long, long>, int> id;
    auto key = [&](Vec3 p) {
        const auto k = std::make_tuple(std::lround(p.x * 1e5), std::lround(p.y * 1e5), std::lround(p.z * 1e5));
        return id.emplace(k, int(id.size())).first->second;
    };
    std::map<std::pair<int, int>, int> e;
    for (size_t t = 0; t + 2 < s.idx.size(); t += 3) {
        const int a = key(s.p[s.idx[t]]), b = key(s.p[s.idx[t + 1]]), c = key(s.p[s.idx[t + 2]]);
        if (a == b || b == c || a == c) continue;
        e[{a, b}]++, e[{b, c}]++, e[{c, a}]++;
    }
    for (const auto& [k, n] : e)
        if (n != 1 || e.count({k.second, k.first}) == 0 || e.at({k.second, k.first}) != 1) return false;
    return !e.empty();
}

// divergence theorem: signed volume > 0 when the triangles face outwards
float volume(const hs::Soup& s) {
    double v = 0;
    for (size_t t = 0; t + 2 < s.idx.size(); t += 3) v += double(dot(s.p[s.idx[t]], cross(s.p[s.idx[t + 1]], s.p[s.idx[t + 2]])));
    return float(v / 6.0);
}

}  // namespace

TEST("Hartflaechen: Quader mit Fase ist geschlossen, zeigt nach aussen, harte Kanten") {
    const hs::Soup b = hs::box({0, 0, 0}, {0.5f, 0.5f, 0.5f}, 0.05f);
    CHECK(watertight(b));
    CHECK(volume(b) > 0.95f && volume(b) < 1.0f);  // a little less than the unit cube (chamfers)
    const MeshData m = hs::toMesh(b, 30.0f);
    // faces, chamfers and corner triangles keep flat normals: far more vertices than welded corners (24)
    CHECK(m.vertices.size() > 40);
    const hs::Soup plain = hs::box({0, 0, 0}, {0.5f, 0.5f, 0.5f}, 0.0f);
    CHECK_EQ(hs::toMesh(plain, 30.0f).vertices.size(), size_t(24));  // 6 faces x 4 corners
    CHECK_NEAR(volume(plain), 1.0f, 1e-4f);
}

TEST("Hartflaechen: Profil mit Loechern (Hackmesser) ist geschlossen") {
    const std::vector<Vec2> outer{{0, 0}, {0.4f, 0}, {0.42f, 0.12f}, {0, 0.12f}};
    const std::vector<std::vector<Vec2>> holes{hs::circle(0.02f, 10), hs::circle(0.02f, 10)};
    std::vector<std::vector<Vec2>> h = holes;
    for (Vec2& p : h[0]) p = p + Vec2{0.1f, 0.06f};
    for (Vec2& p : h[1]) p = p + Vec2{0.25f, 0.06f};
    const hs::Soup s = hs::extrude(outer, h, {0.004f}, 0.001f);
    CHECK(watertight(s));
    const float slab = (0.4f * 0.12f + 0.02f * 0.12f * 0.5f - 2 * PI * 0.02f * 0.02f) * 0.008f;
    CHECK(volume(s) > slab * 0.8f && volume(s) < slab * 1.05f);
}

TEST("Hartflaechen: Keil (Klinge) duenner an der Schneide") {
    const std::vector<Vec2> o{{0, 0}, {0.5f, 0}, {0.5f, 0.05f}, {0, 0.05f}};
    const hs::Soup s = hs::extrude(o, {}, {0.0005f, 0.0005f, 0.004f, 0.004f}, 0.0f);  // edge at y = 0, spine at y = 0.05
    CHECK(watertight(s));
    CHECK_NEAR(volume(s), 0.5f * 0.05f * (0.001f + 0.008f) * 0.5f, 2e-6f);
}

TEST("Hartflaechen: Drehkoerper und Zylinder geschlossen, Polygondreiecke") {
    const hs::Soup c = hs::cylinder(0.1f, 0, 0.3f, 24, 0.01f);
    CHECK(watertight(c));
    CHECK_NEAR(volume(c), PI * 0.01f * 0.3f, 0.002f);
    const hs::Soup dome = hs::lathe({{0, 0}, {0.2f, 0}, {0.2f, 0.1f}, {0.1f, 0.2f}, {0, 0.22f}}, 16);
    CHECK(watertight(dome));
    CHECK(volume(dome) > 0);
    const hs::Soup r = hs::rivet({0, 1, 0}, {0, 0, 1}, 0.01f);
    CHECK(watertight(r));
    CHECK(volume(r) > 0);
    // triangulation: square with a square hole -> 8 triangles, area preserved
    const std::vector<Vec2> sq{{0, 0}, {1, 0}, {1, 1}, {0, 1}}, hole{{0.25f, 0.25f}, {0.75f, 0.25f}, {0.75f, 0.75f}, {0.25f, 0.75f}};
    const std::vector<uint32_t> t = hs::triangulate(sq, {hole});
    CHECK_EQ(t.size(), size_t(24));
}

TEST("Hartflaechen: Rohr entlang eines Pfads und gebogene Platte geschlossen") {
    const hs::Soup tube = hs::sweep(hs::circle(0.01f, 8), {{0, 0, 0}, {0, 0.1f, 0.02f}, {0, 0.2f, 0.0f}, {0.05f, 0.3f, 0}});
    CHECK(watertight(tube));
    CHECK(volume(tube) > 0);
    const hs::Soup ring = hs::sweep(hs::circle(0.01f, 8), {{0.1f, 0, 0}, {0, 0, 0.1f}, {-0.1f, 0, 0}, {0, 0, -0.1f}}, true);
    CHECK(watertight(ring));
    // a cylindrical plate (pauldron-like): curved, thick, closed; normals point away from the axis
    auto f = [](float u, float v, Vec3& p, Vec3& n) {
        const float a = (u - 0.5f) * 2.0f;
        n = {std::sin(a), 0, std::cos(a)};
        p = n * 0.15f + Vec3{0, v * 0.2f, 0};
    };
    const hs::Soup pl = hs::plate(f, 12, 4, 0.004f, 0.0f);
    CHECK(watertight(pl));
    CHECK(volume(pl) > 0);
    const hs::Soup rimmed = hs::plate(f, 12, 4, 0.004f, 0.004f);
    CHECK(rimmed.triangles() > pl.triangles());
    CHECK_EQ(hs::plateBorder(f, 0, 5, 0.004f, 0.05f).size(), size_t(5));
}

TEST("Hartflaechen: Spiegeln dreht die Wicklung mit") {
    hs::Soup s;
    s.append(hs::box({0.2f, 0, 0}, {0.1f, 0.1f, 0.1f}, 0.01f), Mat4::scale({-1, 1, 1}));
    CHECK(volume(s) > 0);
    CHECK(watertight(s));
}

TEST("Hartflaechen: beschnittene Platte (Armloch) ist geschlossen, Raender als Schleifen") {
    auto f = [](float u, float v, Vec3& p, Vec3& n) {
        const float a = (u - 0.5f) * 2.0f;
        n = {std::sin(a), 0, std::cos(a)};
        p = n * 0.15f + Vec3{0, v * 0.3f, 0};
    };
    auto keep = [](float u, float v) { return length(Vec2{u - 0.5f, v - 0.5f}) - 0.2f; };  // round opening in the middle
    const hs::Trimmed t = hs::trimmedPlate(f, keep, 24, 16, 0.004f);
    CHECK(watertight(t.soup));
    CHECK(volume(t.soup) > 0);
    CHECK_EQ(t.borders.size(), size_t(2));  // outer edge + the opening
    // a tube (wrapped) cut to a band has two border loops and is closed
    auto tube = [](float u, float v, Vec3& p, Vec3& n) {
        const float a = u * 2 * PI;
        n = {std::sin(a), 0, std::cos(a)};
        p = n * 0.05f + Vec3{0, v * 0.2f, 0};
    };
    const hs::Trimmed band = hs::trimmedPlate(tube, [](float, float v) { return 0.3f - std::abs(v - 0.5f); }, 32, 10, 0.003f, true);
    CHECK(watertight(band.soup));
    CHECK_EQ(band.borders.size(), size_t(2));
    const hs::Soup rim = hs::rimAlong(band.borders[0], band.borderUV[0], 0.003f, [](Vec2) { return true; }, 0.001f);
    CHECK(watertight(rim));
}

TEST("Hartflaechen: kleine Teile (Nieten) fallen in fernen Stufen weg") {
    hs::Soup s = hs::box({0, 0, 0}, {0.2f, 0.2f, 0.01f}, 0.002f);
    const size_t plate = s.triangles();
    for (int k = 0; k < 5; ++k) s.append(hs::rivet({-0.15f + 0.07f * float(k), 0.15f, 0.01f}, {0, 0, 1}, 0.005f));
    CHECK(s.triangles() > plate);
    hs::dropSmall(s, 0.03f);
    CHECK_EQ(s.triangles(), plate);
}
