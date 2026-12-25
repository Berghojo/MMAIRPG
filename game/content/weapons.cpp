#include "game/content/weapons.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include "engine/render/glb_loader.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/model_asset.hpp"

namespace game {

using mm::Mat4;
using mm::PI;
using mm::Quat;
using mm::Vec2;
using mm::Vec3;
namespace hs = mm::hs;

namespace {

ModelParts mirrorAcrossX(const ModelParts& m) {
    const Mat4 mirror = Mat4::scale({-1, 1, 1});
    auto mirrored = [&](const hs::Soup& soup) {
        hs::Soup out;
        out.append(soup, mirror);
        return out;
    };
    ModelParts out;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        out[s] = mirrored(m[s]);
        for (const hs::Soup& far : m.fartherLods[size_t(s)]) out.fartherLods[size_t(s)].push_back(mirrored(far));
    }
    for (MovingPart mp : m.moving) {
        mp.soup = mirrored(mp.soup);
        for (hs::Soup& far : mp.fartherLods) far = mirrored(far);
        mp.pivot.x = -mp.pivot.x, mp.axis.x = -mp.axis.x;
        out.moving.push_back(std::move(mp));
    }
    for (VentSpec v : m.vents) {
        v.pos.x = -v.pos.x, v.dir.x = -v.dir.x;
        out.vents.push_back(v);
    }
    return out;
}

constexpr MaterialRoles WEAPON_ROLES{METAL, TRIM, LEATHER};

std::vector<hs::Soup> fartherOf(const ModelAssetPart& part) { return {part.lods.begin() + 1, part.lods.end()}; }

void addAssetPart(ModelParts& m, const ModelAssetPart& part) {
    const int slot = resolveSlot(part.slot, WEAPON_ROLES);
    if (part.motion == uint8_t(SteamMotion::None)) {
        m[slot].append(part.lods.front());
        std::vector<hs::Soup>& farther = m.fartherLods[size_t(slot)];
        farther.resize(std::max(farther.size(), part.lods.size() - 1));
        for (size_t k = 1; k < part.lods.size(); ++k) farther[k - 1].append(part.lods[k]);
        return;
    }
    MovingPart mp;
    mp.slot = slot, mp.soup = part.lods.front(), mp.motion = SteamMotion(part.motion);
    mp.pivot = part.pivot, mp.axis = normalize(part.axis), mp.amount = part.amount;
    mp.fartherLods = fartherOf(part);
    m.moving.push_back(std::move(mp));
}

ModelParts partsFromAsset(const ModelAsset& asset) {
    ModelParts m;
    for (const ModelAssetPart& part : asset.parts) addAssetPart(m, part);
    for (const ModelAssetVent& v : asset.vents) m.vents.push_back({v.pos, normalize(v.dir), v.size});
    return m;
}

const std::optional<ModelAsset>* assetNamed(const char* name) {
    if (!name) return nullptr;
    const std::string path = "weapons/" + std::string(name) + ".mmm";
    const std::optional<ModelAsset>& asset = cachedModelAsset(path);
    return asset ? &asset : nullptr;
}

const std::optional<ModelAsset>* setAssetNamed(const char* set, const char* name) {
    return set && name ? assetNamed((std::string(set) + "_" + name).c_str()) : nullptr;
}

}  // namespace

size_t ModelParts::triangles() const {
    size_t n = 0;
    for (const hs::Soup& s : slot) n += s.triangles();
    for (const MovingPart& mp : moving) n += mp.soup.triangles();
    return n;
}

namespace {

constexpr float GRIP_Y = -0.06f;  // the hand's grip axis runs along +Z at this height

Mat4 T(float x, float y, float z) { return Mat4::translate({x, y, z}); }
Mat4 rotX(float a) { return Mat4::rotate(Quat::axisAngle({1, 0, 0}, a)); }
Mat4 rotY(float a) { return Mat4::rotate(Quat::axisAngle({0, 1, 0}, a)); }
Mat4 rotZ(float a) { return Mat4::rotate(Quat::axisAngle({0, 0, 1}, a)); }
/** Generators build along +Y (lathe, cylinder): this turns +Y into +Z (along the grip). */
Mat4 yToZ() { return rotX(PI / 2); }
/** Outlines are drawn in (u = along the weapon = Z, v = up = Y) with thickness along the outline's Z: map to X. */
Mat4 bladePlane() {
    Mat4 m;
    m(0, 0) = 0, m(1, 0) = 0, m(2, 0) = 1;  // outline x (u) -> weapon Z
    m(0, 1) = 0, m(1, 1) = 1, m(2, 1) = 0;  // outline y (v) -> weapon Y
    m(0, 2) = 1, m(1, 2) = 0, m(2, 2) = 0;  // thickness -> weapon X
    return m;
}
float smooth01(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
std::vector<Vec2> offset(std::vector<Vec2> pts, Vec2 d) {
    for (Vec2& p : pts) p = p + d;
    return pts;
}
/** Leather-wrapped grip along +Z between z0 and z1: core with raised wraps, brass ferrule and domed pommel. */
void grip(ModelParts& m, float z0, float z1, float r, int wrapSlot = LEATHER) {
    std::vector<Vec2> prof{{0, z0}};
    const int wraps = std::max(3, int((z1 - z0) / 0.018f));
    for (int k = 0; k <= wraps; ++k) {  // a wrap ridge every ~18 mm
        const float z = z0 + (z1 - z0) * float(k) / float(wraps);
        prof.push_back({r * 0.93f, z});
        if (k < wraps) prof.push_back({r * 1.04f, z + (z1 - z0) / float(wraps) * 0.5f});
    }
    prof.push_back({0, z1});
    m[wrapSlot].append(hs::lathe(prof, 10), T(0, GRIP_Y, 0) * yToZ());
}

void pommel(ModelParts& m, float z, float r) {
    const hs::Soup p = hs::lathe({{0, -r * 1.3f}, {r * 0.75f, -r * 1.2f}, {r, -r * 0.6f}, {r * 1.05f, 0}, {r * 0.7f, r * 0.5f}, {r * 0.55f, r * 0.75f}, {0, r * 0.8f}}, 12);
    m[TRIM].append(p, T(0, GRIP_Y, z) * yToZ());
}


// ------------------------------------------------------------------------------------------------ steam machinery

void addMoving(ModelParts& m, int slot, hs::Soup soup, SteamMotion motion, Vec3 pivot, Vec3 axis, float amount) {
    m.moving.push_back({slot, std::move(soup), motion, pivot, normalize(axis), amount});
}
/** Brass steam cylinder along +Z (z0..z1) at (x, y) with end caps, and its iron piston rod sliding out of the front
 * end by `stroke` at the impact. */
void steamCylinder(ModelParts& m, float x, float y, float z0, float z1, float r, float stroke) {
    m[TRIM].append(hs::cylinder(r, z0, z1, 12, r * 0.25f), T(x, y, 0) * yToZ());
    for (float z : {z0, z1}) m[METAL].append(hs::cylinder(r * 1.18f, z - 0.004f, z + 0.004f, 12, 0.0015f), T(x, y, 0) * yToZ());
    hs::Soup rod;
    rod.append(hs::cylinder(r * 0.42f, z1 - 0.01f, z1 + 0.045f, 8, 0.001f), T(x, y, 0) * yToZ());
    rod.append(hs::cylinder(r * 0.75f, z1 + 0.045f, z1 + 0.055f, 8, 0.0015f), T(x, y, 0) * yToZ());  // crosshead
    addMoving(m, METAL, std::move(rod), SteamMotion::Piston, {x, y, z1}, {0, 0, 1}, stroke);
    m.vents.push_back({{x, y, z0 - 0.006f}, normalize(Vec3{x > 0 ? 0.5f : (x < 0 ? -0.5f : 0.0f), 0.5f, -1}), r * 4});
}
/** Flywheel / gear turning about `axis` (one of the frame axes, frame `at` maps local Z onto it). */
void flywheel(ModelParts& m, const Mat4& at, Vec3 centre, Vec3 axis, float r, int teeth, float turns) {
    hs::Soup g;
    g.append(hs::extrude(hs::gearOutline(teeth, r * 0.86f, r), {hs::circle(r * 0.55f, 12)}, {0.0035f}, 0.0008f), at);
    for (int k = 0; k < 3; ++k)  // three spokes and a hub
        g.append(hs::box({r * 0.4f, 0, 0}, {r * 0.3f, r * 0.07f, 0.0026f}, 0.0006f), at * rotZ(float(k) * 2 * PI / 3));
    g.append(hs::cylinder(r * 0.16f, -0.006f, 0.006f, 10, 0.0015f), at * rotX(PI / 2));
    addMoving(m, TRIM, std::move(g), SteamMotion::Spin, centre, axis, turns);
}
/** Pressure gauge: brass bezel, glowing dial facing `n` (frame `at` maps local +Y onto n) and a needle on it. */
void gauge(ModelParts& m, const Mat4& at, Vec3 centre, Vec3 n, float r, float sweep) {
    m[TRIM].append(hs::lathe({{0, -0.004f}, {r, -0.004f}, {r * 1.08f, 0.002f}, {r * 0.92f, 0.004f}, {0, 0.002f}}, 14), at);
    m[GLOW].append(hs::cylinder(r * 0.88f, 0.0f, 0.0035f, 14), at);
    hs::Soup needle;
    needle.append(hs::box({0, 0.0055f, r * 0.4f}, {0.0012f, 0.0008f, r * 0.45f}, 0), at * rotY(-sweep * 0.5f));
    addMoving(m, METAL, std::move(needle), SteamMotion::Needle, centre, n, sweep);
}
/** Glass energy chamber along +Z (z0..z1) at (x, y): the glowing steam core in a caged brass frame, end caps and
 * clamp bands. The blue core is the signature of every steam weapon. */
void energyChamber(ModelParts& m, float x, float y, float z0, float z1, float r) {
    const Mat4 axis = T(x, y, 0) * yToZ();
    m[GLOW].append(hs::cylinder(r, z0, z1, 14, r * 0.3f), axis);
    for (float z : {z0, z1}) m[TRIM].append(hs::cylinder(r * 1.3f, z - 0.007f, z + 0.007f, 14, 0.002f), axis);
    constexpr int BARS = 4;
    for (int k = 0; k < BARS; ++k) {
        const float a = (float(k) + 0.5f) * 2 * PI / BARS;
        const Vec3 d{std::cos(a) * r * 1.12f, std::sin(a) * r * 1.12f, 0};
        m[METAL].append(hs::sweep(hs::circle(r * 0.14f, 5), {Vec3{x, y, z0} + d, Vec3{x, y, z1} + d}));
    }
}
/** A brass ring of radius `r` round the axis `axis` through `centre` that spins with the steam drive. */
void spinningRing(ModelParts& m, Vec3 centre, Vec3 axis, Vec3 across, float r, float thick, float turns) {
    const Vec3 a = normalize(axis), u = normalize(across), v = cross(a, u);
    std::vector<Vec3> ring;
    constexpr int SEGMENTS = 18;
    for (int k = 0; k < SEGMENTS; ++k) {
        const float t = float(k) * 2 * PI / SEGMENTS;
        ring.push_back(centre + u * (std::cos(t) * r) + v * (std::sin(t) * r));
    }
    hs::Soup soup = hs::sweep(hs::roundRect(thick, thick * 1.6f, thick * 0.3f), ring, true, a);
    addMoving(m, TRIM, std::move(soup), SteamMotion::Spin, centre, a, turns);
}
/** Short exhaust stack from `base` towards `dir`, its mouth a vent. */
void exhaust(ModelParts& m, Vec3 base, Vec3 dir, float len, float r, float puff) {
    dir = normalize(dir);
    m[METAL].append(hs::sweep(hs::circle(r, 8), {base, base + dir * len}));
    m[TRIM].append(hs::sweep(hs::circle(r * 1.3f, 8), {base + dir * (len - 0.008f), base + dir * (len + 0.002f)}));
    m.vents.push_back({base + dir * (len + 0.004f), dir, puff});
}

/**
 * Oversizes a weapon beyond its grip: everything past z0 is `len` times longer and, from `crossFrom` on (ramping in
 * over 6 cm), `cross` times thicker around the grip axis, so the blade or head is huge while the hand still fits.
 */
struct Enlarge {
    float z0, len, cross, crossFrom;
    Vec3 operator()(Vec3 p) const {
        if (p.z <= z0) return p;
        const float s = 1.0f + (cross - 1.0f) * smooth01(crossFrom, crossFrom + 0.06f, p.z);
        return {p.x * s, GRIP_Y + (p.y - GRIP_Y) * s, z0 + (p.z - z0) * len};
    }
    Vec3 dir(Vec3 at, Vec3 d) const { return normalize((*this)(at + d * 0.01f) - (*this)(at)); }
};
void enlarge(ModelParts& m, const Enlarge& e) {
    for (hs::Soup& s : m.slot)
        for (Vec3& p : s.p) p = e(p);
    for (MovingPart& mp : m.moving) {
        for (Vec3& p : mp.soup.p) p = e(p);
        const Vec3 a = e.dir(mp.pivot, mp.axis);
        if (mp.motion == SteamMotion::Piston) mp.amount *= length(e(mp.pivot + mp.axis * 0.01f) - e(mp.pivot)) / 0.01f;
        mp.pivot = e(mp.pivot), mp.axis = a;
    }
    for (VentSpec& v : m.vents) {
        v.dir = e.dir(v.pos, v.dir), v.pos = e(v.pos);
        v.size *= e.cross;
    }
}

/**
 * Curves a blade along its length: past z0 every point drops towards the edge (-Y) by `drop` metres at z1, growing with
 * the square of the distance, so the blade sweeps forward like a falchion and its spine machinery follows.
 */
struct Bend {
    float z0, z1, drop;
    Vec3 operator()(Vec3 p) const {
        const float t = std::max(0.0f, (p.z - z0) / (z1 - z0));
        return {p.x, p.y - drop * t * t, p.z};
    }
    Vec3 dir(Vec3 at, Vec3 d) const { return normalize((*this)(at + d * 0.01f) - (*this)(at)); }
};
void bend(ModelParts& m, const Bend& b) {
    for (hs::Soup& s : m.slot)
        for (Vec3& p : s.p) p = b(p);
    for (MovingPart& mp : m.moving) {
        for (Vec3& p : mp.soup.p) p = b(p);
        mp.axis = b.dir(mp.pivot, mp.axis), mp.pivot = b(mp.pivot);
    }
    for (VentSpec& v : m.vents) v.dir = b.dir(v.pos, v.dir), v.pos = b(v.pos);
}

// ------------------------------------------------------------------------------------------------ cleaver

/** Butcher's cleaver (Klinge, concept art): broad wedge-ground blade with three punched holes, a serrated spine
 * and an angled tip, brass heel plates with rivets, wrapped grip and pommel. */
ModelParts cleaver() {
    ModelParts m;
    std::vector<Vec2> o{{0.07f, -0.2f},  {0.16f, -0.212f}, {0.26f, -0.22f}, {0.36f, -0.222f}, {0.43f, -0.212f}, {0.475f, -0.175f},
                        {0.49f, -0.075f}, {0.468f, -0.044f}};
    for (int k = 0; k < 6; ++k) {  // teeth along the spine towards the tip (u descending)
        const float u = 0.44f - 0.024f * float(k);
        o.push_back({u, -0.03f});
        o.push_back({u - 0.012f, -0.042f});
    }
    o.insert(o.end(), {{0.25f, -0.042f}, {0.1f, -0.042f}, {0.07f, -0.055f}});
    std::vector<std::vector<Vec2>> holes{offset(hs::circle(0.019f, 12), {0.19f, -0.125f}), offset(hs::circle(0.019f, 12), {0.285f, -0.13f}),
                                         offset(hs::circle(0.014f, 10), {0.375f, -0.13f})};
    // wedge: thick spine, keen edge (half-thickness per vertex from its height)
    std::vector<float> half;
    auto h = [](Vec2 p) { return 0.0007f + 0.0043f * smooth01(-0.205f, -0.07f, p.y); };
    for (const Vec2& p : o) half.push_back(h(p));
    for (const auto& hole : holes)
        for (const Vec2& p : hole) half.push_back(h(p));
    m[METAL].append(hs::extrude(o, holes, half, 0.0006f), bladePlane());
    for (const Vec2& rv : {Vec2{0.25f, -0.050f}, Vec2{0.34f, -0.050f}, Vec2{0.42f, -0.055f}}) {
        for (float sx : {1.0f, -1.0f}) m[TRIM].append(hs::rivet({sx * (h(rv) + 0.001f), rv.y, rv.x}, {sx, 0, 0}, 0.0048f));
    }
    // brass heel plates riveted through the blade, both faces
    const std::vector<Vec2> heel{{0.07f, -0.17f}, {0.13f, -0.17f}, {0.15f, -0.12f}, {0.13f, -0.05f}, {0.07f, -0.05f}};
    for (float sx : {1.0f, -1.0f}) {
        const float x = sx * (h({0, -0.11f}) + 0.0018f);
        m[TRIM].append(hs::extrude(heel, 0.0018f, 0.0008f), T(x, 0, 0) * bladePlane());
        for (Vec2 rv : {Vec2{0.09f, -0.145f}, Vec2{0.09f, -0.075f}, Vec2{0.125f, -0.11f}})
            m[TRIM].append(hs::rivet({x + sx * 0.0018f, rv.y, rv.x}, {sx, 0, 0}, 0.0055f));
    }
    // bolster between blade and grip, wrapped grip, pommel
    m[TRIM].append(hs::box({0, GRIP_Y + 0.004f, 0.062f}, {0.011f, 0.026f, 0.012f}, 0.003f));
    grip(m, -0.075f, 0.05f, 0.0155f);
    pommel(m, -0.082f, 0.017f);
    // steam drive: a cylinder along the spine pushing a rod towards the tip, a gear over the heel and a stack
    steamCylinder(m, 0, -0.029f, 0.085f, 0.2f, 0.011f, 0.035f);
    for (float z : {0.11f, 0.17f}) m[METAL].append(hs::box({0, -0.038f, z}, {0.006f, 0.006f, 0.004f}, 0.001f));  // saddles
    flywheel(m, T(h({0, -0.11f}) + 0.0075f, -0.11f, 0.112f) * rotY(PI / 2), {h({0, -0.11f}) + 0.0075f, -0.11f, 0.112f}, {1, 0, 0}, 0.03f, 12, 2.0f);
    exhaust(m, {0, -0.04f, 0.245f}, {0, 1, 0.35f}, 0.04f, 0.006f, 0.1f);
    bend(m, {0.1f, 0.49f, 0.07f});  // the concept's sweeping falchion blades
    enlarge(m, {0.07f, 1.6f, 1.6f, 0.07f});
    return m;
}

// ------------------------------------------------------------------------------------------------ sabre

/** Bollwerk's falchion: a curved blade widening towards a clipped tip, fuller groove along the spine side, basket
 * guard with knuckle bow and a shell, wire-wrapped grip. */
ModelParts sabre() {
    ModelParts m;
    const int N = 14;
    std::vector<Vec2> edge, spine;
    for (int i = 0; i <= N; ++i) {
        const float t = float(i) / float(N), z = 0.075f + 0.74f * t;
        const float c = GRIP_Y + 0.11f * t * t;       // the blade curves back towards the spine
        const float w = 0.048f + 0.062f * t * t;      // falchion (concept art): broad, widening towards the tip
        edge.push_back({z, c - w * 0.62f});
        spine.push_back({z - (i == N ? 0.06f : 0.0f), c + w * 0.38f});  // clipped tip
    }
    std::vector<Vec2> o = edge;
    o.push_back({0.075f + 0.74f + 0.03f, GRIP_Y + 0.11f - 0.01f});  // point
    for (int i = N; i >= 0; --i) o.push_back(spine[size_t(i)]);
    std::vector<float> half;
    for (size_t i = 0; i < o.size(); ++i) {
        const bool onEdge = i < edge.size();
        half.push_back(onEdge ? 0.0007f : (i == edge.size() ? 0.0009f : 0.0042f));
    }
    m[METAL].append(hs::extrude(o, {}, half, 0.0005f), bladePlane());
    // guard: cross bar, shell over the hand, knuckle bow from the bar to the pommel
    m[TRIM].append(hs::box({0, GRIP_Y, 0.066f}, {0.012f, 0.05f, 0.008f}, 0.003f));
    m[TRIM].append(hs::plate(
                       [](float u, float v, Vec3& p, Vec3& n) {
                           const float a = (u - 0.5f) * 2.2f, b = v * 0.9f;
                           n = {std::sin(a) * std::cos(b), std::sin(b), std::cos(a) * std::cos(b)};
                           p = n * 0.045f;
                       },
                       10, 4, 0.0025f, 0.0022f, 4u),
                   T(0, GRIP_Y, 0.05f) * rotX(-PI / 2));
    std::vector<Vec3> bow;
    for (int k = 0; k <= 10; ++k) {
        const float t = float(k) / 10.0f;
        bow.push_back({0, GRIP_Y - 0.045f - 0.02f * std::sin(t * PI), 0.062f - 0.15f * t});
    }
    m[TRIM].append(hs::sweep(hs::circle(0.0045f, 6), bow));
    grip(m, -0.085f, 0.058f, 0.014f);
    for (float z : {-0.06f, -0.01f, 0.04f})  // brass wire rings
        m[TRIM].append(hs::sweep(hs::circle(0.0018f, 5), [&] {
            std::vector<Vec3> ring;
            for (int k = 0; k < 10; ++k) ring.push_back({0.0158f * std::cos(float(k) * PI / 5), GRIP_Y + 0.0158f * std::sin(float(k) * PI / 5), z});
            return ring;
        }(), true));
    pommel(m, -0.092f, 0.016f);
    // steam drive: twin cylinders on the blade faces under the spine, a pressure gauge on the guard, a stack behind
    for (float sx : {1.0f, -1.0f}) {
        steamCylinder(m, sx * 0.0128f, -0.047f, 0.1f, 0.24f, 0.0085f, 0.05f);
        for (float z : {0.13f, 0.2f}) m[METAL].append(hs::box({sx * 0.0062f, -0.047f, z}, {0.0025f, 0.005f, 0.004f}, 0.0008f));
    }
    gauge(m, T(0.012f, -0.026f, 0.066f) * rotZ(-PI / 2), {0.012f, -0.026f, 0.066f}, {1, 0, 0}, 0.013f, 2.4f);
    exhaust(m, {0, -0.012f, 0.062f}, {0, 1, -0.6f}, 0.035f, 0.0055f, 0.08f);
    enlarge(m, {0.075f, 1.45f, 1.5f, 0.075f});
    return m;
}

// ------------------------------------------------------------------------------------------------ steam hammer

ModelParts steamHammer() {
    ModelParts m;
    m[LEATHER].append(hs::cylinder(0.019f, -0.22f, 0.66f, 12, 0.004f), T(0, GRIP_Y, 0) * yToZ());
    grip(m, -0.2f, -0.02f, 0.023f, CLOTH2);
    for (float z : {0.1f, 0.4f, 0.62f}) m[TRIM].append(hs::cylinder(0.024f, -0.012f, 0.012f, 12, 0.003f), T(0, GRIP_Y, z) * yToZ());
    energyChamber(m, 0, GRIP_Y, 0.12f, 0.38f, 0.026f);
    energyChamber(m, 0, GRIP_Y, 0.42f, 0.6f, 0.026f);
    for (float sx : {1.0f, -1.0f}) {
        steamCylinder(m, sx * 0.05f, GRIP_Y, 0.3f, 0.52f, 0.013f, 0.05f);
        for (float z : {0.34f, 0.48f}) m[METAL].append(hs::box({sx * 0.036f, GRIP_Y, z}, {0.012f, 0.006f, 0.006f}, 0.001f));
    }
    // head: an iron drum across the shaft with brass end bands, a piston on top and a glowing pressure window
    const Mat4 head = T(0, GRIP_Y, 0.72f);
    m[METAL].append(hs::cylinder(0.07f, -0.14f, 0.14f, 20, 0.012f), head);
    for (float y : {-0.13f, 0.13f}) m[TRIM].append(hs::cylinder(0.076f, y - 0.018f, y + 0.018f, 20, 0.004f), head);
    hs::Soup face;  // striking face: a steam ram that slams out at the impact
    face.append(hs::lathe({{0, -0.155f}, {0.05f, -0.155f}, {0.06f, -0.14f}, {0.04f, -0.1f}, {0, -0.1f}}, 16), head);
    addMoving(m, TRIM, std::move(face), SteamMotion::Piston, {0, GRIP_Y - 0.14f, 0.72f}, {0, -1, 0}, 0.04f);
    m[METAL].append(hs::cylinder(0.018f, 0.0f, 0.12f, 10, 0.003f), head * rotX(PI / 2) * T(0, 0.06f, 0));
    m[TRIM].append(hs::cylinder(0.026f, 0.0f, 0.02f, 10, 0.004f), head * rotX(PI / 2) * T(0, 0.17f, 0));
    m[GLOW].append(hs::box({-0.068f, 0, 0}, {0.006f, 0.05f, 0.022f}, 0.002f), head);
    for (int k = 0; k < 6; ++k) {
        const float a = float(k) * PI / 3;
        for (float y : {-0.1f, 0.1f}) m[TRIM].append(hs::rivet({std::sin(a) * 0.071f, y, std::cos(a) * 0.071f}, {std::sin(a), 0, std::cos(a)}, 0.006f), head);
    }
    pommel(m, -0.225f, 0.022f);
    // flywheel on the outer face (+x: away from the back when stowed), gauge on the other
    flywheel(m, T(0.08f, GRIP_Y, 0.72f) * rotY(PI / 2), {0.08f, GRIP_Y, 0.72f}, {1, 0, 0}, 0.05f, 14, 2.0f);
    m[METAL].append(hs::cylinder(0.012f, 0.0f, 0.012f, 10, 0.002f), T(0.068f, GRIP_Y, 0.72f) * rotZ(-PI / 2));  // axle boss
    gauge(m, T(-0.075f, GRIP_Y + 0.07f, 0.72f) * rotZ(PI / 2), {-0.075f, GRIP_Y + 0.07f, 0.72f}, {-1, 0, 0}, 0.018f, 2.6f);
    for (float sz : {1.0f, -1.0f}) exhaust(m, {0, GRIP_Y + 0.14f, 0.72f + sz * 0.04f}, {0, 1, sz * 0.4f}, 0.04f, 0.008f, 0.14f);
    enlarge(m, {0.0f, 1.3f, 1.8f, 0.6f});
    return m;
}

// ------------------------------------------------------------------------------------------------ lantern staff

/** Feldscher's staff (concept art): a brass-ringed iron shaft, a scrollwork crook at the top from which a caged
 * lantern hangs, its glass glowing. */
ModelParts lanternStaff() {
    ModelParts m;
    m[METAL].append(hs::cylinder(0.016f, -0.46f, 1.1f, 12, 0.003f), T(0, GRIP_Y, 0) * yToZ());
    grip(m, -0.1f, 0.08f, 0.02f, CLOTH2);
    for (float z : {-0.44f, -0.12f, 0.1f, 0.5f, 0.85f, 1.08f})
        m[TRIM].append(hs::lathe({{0, -0.014f}, {0.021f, -0.014f}, {0.025f, -0.004f}, {0.025f, 0.004f}, {0.021f, 0.014f}, {0, 0.014f}}, 12),
                       T(0, GRIP_Y, z) * yToZ());
    // crook: a scroll curling forward and down from the top of the shaft (in the Y-Z plane, towards -Y)
    std::vector<Vec3> crook;
    for (int k = 0; k <= 28; ++k) {
        const float t = float(k) / 28.0f, a = t * 1.65f * PI, r = 0.11f * (1.0f - 0.55f * t);
        crook.push_back({0, GRIP_Y - 0.11f + r * std::cos(a) + 0.0f, 1.1f + r * std::sin(a)});
    }
    crook.front() = {0, GRIP_Y, 1.1f};
    m[TRIM].append(hs::sweep(hs::roundRect(0.014f, 0.01f, 0.003f), crook, false, {1, 0, 0}));
    // the lantern hangs below the crook's apex (towards -Z, i.e. down while the staff is held upright)
    const Vec3 apex{0, GRIP_Y - 0.125f, 1.21f};
    m[METAL].append(hs::sweep(hs::circle(0.003f, 5), {apex, apex - Vec3{0, 0, 0.036f}}));
    const Mat4 L = T(apex.x, apex.y, apex.z - 0.036f - 0.12f) * yToZ() * Mat4::scale({1.24f, 1.24f, 1.24f});
    m[TRIM].append(hs::lathe({{0, 0.06f}, {0.038f, 0.06f}, {0.044f, 0.05f}, {0.032f, 0.078f}, {0.014f, 0.095f}, {0.009f, 0.105f}, {0, 0.105f}}, 12), L);
    m[TRIM].append(hs::lathe({{0, -0.072f}, {0.032f, -0.072f}, {0.044f, -0.058f}, {0.04f, -0.05f}, {0, -0.05f}}, 12), L);
    m[GLOW].append(hs::lathe({{0, -0.05f}, {0.028f, -0.045f}, {0.032f, 0.0f}, {0.028f, 0.045f}, {0, 0.05f}}, 12), L);
    for (int k = 0; k < 6; ++k) {  // cage bars
        const float a = float(k) * PI / 3;
        const Vec3 d{std::sin(a), 0, std::cos(a)};
        m[METAL].append(hs::sweep(hs::circle(0.0022f, 4), {d * 0.036f + Vec3{0, -0.052f, 0}, d * 0.034f, d * 0.036f + Vec3{0, 0.055f, 0}}), L);
    }
    m[TRIM].append(hs::sweep(hs::circle(0.003f, 5), [] {
        std::vector<Vec3> ring;
        for (int k = 0; k < 14; ++k) ring.push_back({0.035f * std::cos(float(k) * PI / 7), 0, 0.035f * std::sin(float(k) * PI / 7)});
        return ring;
    }(), true), L);
    pommel(m, -0.47f, 0.02f);
    energyChamber(m, 0, GRIP_Y, 0.88f, 1.04f, 0.03f);
    const Vec3 lantern{apex.x, apex.y, apex.z - 0.135f};
    spinningRing(m, lantern, {0, 0, 1}, {1, 0, 0}, 0.06f, 0.0045f, 1.5f);
    spinningRing(m, lantern, {0, -1, -0.35f}, {1, 0, 0}, 0.07f, 0.004f, 1.0f);
    // steam drive: a cylinder clamped to the shaft, a gauge below it, a chimney on the lantern roof
    steamCylinder(m, 0.027f, GRIP_Y, 0.56f, 0.76f, 0.0095f, 0.04f);
    for (float z : {0.6f, 0.72f}) m[METAL].append(hs::box({0.018f, GRIP_Y, z}, {0.004f, 0.006f, 0.006f}, 0.001f));
    gauge(m, T(0.021f, GRIP_Y, 0.32f) * rotZ(-PI / 2), {0.021f, GRIP_Y, 0.32f}, {1, 0, 0}, 0.017f, 2.4f);
    exhaust(m, {apex.x, apex.y, apex.z - 0.035f}, {0, 0.25f, 1}, 0.03f, 0.005f, 0.1f);
    enlarge(m, {0.1f, 1.15f, 1.3f, 0.1f});
    return m;
}

// ------------------------------------------------------------------------------------------------ steam rifle

/** Schuetze's steam rifle (concept art): shaped wooden stock, iron receiver with brass side plates, long barrel with
 * cooling rings and a muzzle brake, telescopic sight, pressure canister with gauge, glowing feed tubes. */
ModelParts steamRifle() {
    constexpr float BARREL_RADIUS = 0.015f;
    ModelParts m;
    // stock and fore-end (LEATHER slot = dark oiled wood/leather), profile in (u = Z, v = Y)
    const std::vector<Vec2> stock{{-0.36f, -0.115f}, {-0.3f, -0.12f}, {-0.12f, -0.085f}, {-0.07f, -0.1f}, {-0.035f, -0.1f}, {-0.02f, -0.045f},
                                  {0.02f, -0.03f},   {0.02f, -0.012f}, {-0.1f, -0.01f},   {-0.3f, -0.02f}, {-0.365f, -0.03f}};
    m[LEATHER].append(hs::extrude(stock, 0.019f, 0.006f), bladePlane());
    m[METAL].append(hs::box({0, -0.074f, -0.36f}, {0.02f, 0.046f, 0.006f}, 0.002f));  // butt plate
    const std::vector<Vec2> fore{{0.14f, -0.035f}, {0.36f, -0.03f}, {0.37f, -0.012f}, {0.14f, -0.008f}};
    m[LEATHER].append(hs::extrude(fore, 0.016f, 0.004f), bladePlane());
    // receiver with brass plates and a trigger guard
    m[METAL].append(hs::box({0, -0.012f, 0.08f}, {0.021f, 0.027f, 0.075f}, 0.004f));
    for (float sx : {1.0f, -1.0f}) {
        m[TRIM].append(hs::box({sx * 0.0225f, -0.012f, 0.08f}, {0.0015f, 0.02f, 0.06f}, 0.0008f));
        for (float z : {0.03f, 0.13f}) m[TRIM].append(hs::rivet({sx * 0.024f, -0.012f, z}, {sx, 0, 0}, 0.0035f));
    }
    std::vector<Vec3> guard;
    for (int k = 0; k <= 8; ++k) {
        const float t = float(k) / 8.0f;
        guard.push_back({0, -0.04f - 0.03f * std::sin(t * PI), 0.03f + 0.07f * t});
    }
    m[METAL].append(hs::sweep(hs::roundRect(0.008f, 0.003f, 0.001f), guard, false, {1, 0, 0}));
    // barrel, cooling rings, muzzle brake
    m[METAL].append(hs::cylinder(BARREL_RADIUS, 0.15f, 0.9f, 12, 0.002f), T(0, -0.002f, 0) * yToZ());
    for (int k = 0; k < 5; ++k) m[TRIM].append(hs::cylinder(0.02f, -0.006f, 0.006f, 14, 0.002f), T(0, -0.002f, 0.38f + 0.09f * float(k)) * yToZ());
    m[TRIM].append(hs::lathe({{0, 0}, {0.011f, 0}, {0.017f, 0.006f}, {0.017f, 0.05f}, {0.014f, 0.056f}, {0.008f, 0.056f}, {0, 0.05f}}, 12),
                   T(0, -0.002f, 0.9f) * yToZ());
    for (float sx : {1.0f, -1.0f}) m[METAL].append(hs::box({sx * 0.017f, -0.002f, 0.93f}, {0.002f, 0.006f, 0.012f}, 0.0008f));  // brake ports
    // telescopic sight on two rings
    m[TRIM].append(hs::lathe({{0, -0.13f}, {0.017f, -0.13f}, {0.017f, -0.09f}, {0.012f, -0.07f}, {0.012f, 0.07f}, {0.016f, 0.1f}, {0.016f, 0.13f}, {0, 0.13f}}, 14),
                   T(0, 0.04f, 0.06f) * yToZ());
    for (float z : {0.0f, 0.13f}) m[METAL].append(hs::box({0, 0.022f, z}, {0.006f, 0.012f, 0.006f}, 0.0015f));
    for (float z : {-0.071f, 0.191f}) m[GLOW].append(hs::cylinder(0.012f, -0.0015f, 0.0015f, 12), T(0, 0.04f, z) * yToZ());
    // pressure canister under the receiver, with gauge and feed tubes
    m[TRIM].append(hs::lathe({{0, -0.11f}, {0.02f, -0.11f}, {0.027f, -0.095f}, {0.027f, 0.095f}, {0.02f, 0.11f}, {0, 0.11f}}, 16),
                   T(0, -0.068f, 0.12f) * yToZ());
    for (float z : {0.05f, 0.19f}) m[METAL].append(hs::cylinder(0.029f, -0.006f, 0.006f, 16, 0.002f), T(0, -0.068f, z) * yToZ());
    m[TRIM].append(hs::cylinder(0.018f, 0.0f, 0.008f, 14, 0.002f), T(0.027f, -0.068f, 0.12f) * rotZ(-PI / 2));
    m[GLOW].append(hs::cylinder(0.014f, 0.006f, 0.0095f, 14), T(0.027f, -0.068f, 0.12f) * rotZ(-PI / 2));
    for (float sx : {1.0f, -1.0f}) {
        std::vector<Vec3> tube{{sx * 0.022f, -0.05f, 0.21f}, {sx * 0.026f, -0.03f, 0.23f}, {sx * 0.016f, -0.01f, 0.25f}, {sx * 0.012f, -0.002f, 0.28f}};
        m[GLOW].append(hs::sweep(hs::circle(0.0035f, 6), tube));
    }
    energyChamber(m, 0, 0.034f, 0.24f, 0.74f, 0.02f);
    // pressure tank under the barrel: dark iron, brass bands (the concept's heavy, two-storey rifle)
    m[METAL].append(hs::cylinder(0.019f, 0.38f, 0.8f, 14, 0.005f), T(0, -0.04f, 0) * yToZ());
    for (float z : {0.42f, 0.59f, 0.76f}) m[TRIM].append(hs::cylinder(0.022f, -0.008f, 0.008f, 14, 0.002f), T(0, -0.04f, z) * yToZ());
    for (float z : {0.45f, 0.72f}) m[METAL].append(hs::box({0, -0.021f, z}, {0.007f, 0.01f, 0.008f}, 0.001f));  // saddles to the barrel
    for (float z : {0.36f, 0.5f}) m[METAL].append(hs::box({0, 0.015f, z}, {0.005f, 0.008f, 0.005f}, 0.001f));
    for (float sx : {1.0f, -1.0f}) steamCylinder(m, sx * 0.03f, -0.006f, 0.17f, 0.3f, 0.0105f, 0.03f);
    // steam drive: a bolt that kicks back with the shot, a gear on the receiver, steam out of the brake ports
    hs::Soup bolt;
    bolt.append(hs::cylinder(0.0045f, 0.0f, 0.03f, 8, 0.001f), T(0.021f, 0.006f, 0.1f) * rotZ(-PI / 2));
    bolt.append(hs::lathe({{0, -0.008f}, {0.006f, -0.007f}, {0.0075f, 0}, {0.006f, 0.007f}, {0, 0.008f}}, 8), T(0.054f, 0.006f, 0.1f) * rotZ(-PI / 2));
    addMoving(m, METAL, std::move(bolt), SteamMotion::Piston, {0.021f, 0.006f, 0.1f}, {0, 0, -1}, 0.045f);
    flywheel(m, T(-0.028f, -0.014f, 0.08f) * rotY(-PI / 2), {-0.028f, -0.014f, 0.08f}, {-1, 0, 0}, 0.019f, 10, 1.0f);
    for (float sx : {1.0f, -1.0f}) m.vents.push_back({{sx * 0.02f, -0.002f, 0.93f}, normalize(Vec3{sx, 0.25f, 0.1f}), 0.07f});
    enlarge(m, {0.2f, 1.3f, 1.7f, 0.2f});  // the concept's massive rifle: barrel, chamber and canister thicken past the grip
    return m;
}

// ------------------------------------------------------------------------------------------------ shields

/** Tower shield (Bollwerk): a tall board bulging outwards, rolled brass rim, riveted straps, a lit viewing slot
 * under a hood and a brass gear emblem. Left forearm frame, facing +X (sx mirrors). */
ModelParts towerShield(float sx) {
    ModelParts m;
    const float y0 = -0.66f, y1 = 0.37f, hw = 0.27f, x0 = 0.088f, bulge = 0.05f;
    auto board = [&](float u, float v, Vec3& p, Vec3& n) {
        const float a = (u - 0.5f) * 1.1f;  // across the width
        const float z = std::sin(a) / std::sin(0.55f) * hw;
        const float x = x0 + bulge * (std::cos(a) - std::cos(0.55f)) / (1 - std::cos(0.55f));
        p = {x, y0 + (y1 - y0) * v, z};
        n = normalize(Vec3{std::cos(a), 0, std::sin(a) * 0.35f});
    };
    // arched top and a shallow point at the foot (concept art); the border is trimmed, not the grid
    auto keep = [](float u, float v) {
        const float x = 2 * u - 1;
        const float top = 1.0f - 0.11f * x * x, foot = 0.035f * std::abs(x);
        return std::min({top - v, v - foot, u - 0.004f, 0.996f - u}) * 0.3f;
    };
    const hs::Trimmed tb = hs::trimmedPlate(board, keep, 28, 30, 0.014f);
    m[METAL].append(tb.soup);
    for (size_t k = 0; k < tb.borders.size(); ++k) {
        m[TRIM].append(hs::rimAlong(tb.borders[k], tb.borderUV[k], 0.012f, [](Vec2) { return true; }, -0.002f, 8));
        // rivet frame just inside the rim
        for (size_t i = 0; i < tb.borders[k].size(); i += 5) {
            const Vec2 uv = tb.borderUV[k][i];
            Vec3 p, n;
            board(0.5f + (uv.x - 0.5f) * 0.94f, 0.5f + (uv.y - 0.5f) * 0.95f, p, n);
            m[TRIM].append(hs::rivet(p + n * 0.0145f, n, 0.0075f));
        }
    }
    // raised inner panel: a second, smaller brass frame
    auto inner = [&](float u, float v) { return keep(0.5f + (u - 0.5f) * 1.2f, 0.5f + (v - 0.5f) * 1.18f); };
    const hs::Trimmed ti = hs::trimmedPlate(board, inner, 28, 30, 0.014f);
    for (size_t k = 0; k < ti.borders.size(); ++k) {
        std::vector<std::pair<Vec3, Vec3>> lifted = ti.borders[k];
        m[TRIM].append(hs::rimAlong(lifted, ti.borderUV[k], 0.0065f, [](Vec2) { return true; }, 0.003f, 6));
    }
    // vertical straps with rivets, following the bulge
    for (float u : {0.2f, 0.8f}) {
        std::vector<Vec3> strap;
        for (int k = 0; k <= 8; ++k) {
            Vec3 p, n;
            board(u, 0.06f + 0.86f * float(k) / 8, p, n);
            strap.push_back(p + n * 0.013f);
            if (k % 2 == 0) m[TRIM].append(hs::rivet(p + n * 0.0165f, n, 0.0065f));
        }
        m[TRIM].append(hs::sweep(hs::roundRect(0.003f, 0.026f, 0.001f), strap, false, {1, 0, 0}));
    }
    // viewing slot and hood near the top
    Vec3 sp, sn;
    board(0.5f, 0.86f, sp, sn);
    m[GLOW].append(hs::box(sp + Vec3{0.007f, 0, 0}, {0.004f, 0.012f, 0.1f}, 0.002f));
    m[TRIM].append(hs::box(sp + Vec3{0.018f, 0.024f, 0}, {0.012f, 0.006f, 0.12f}, 0.003f));
    m[TRIM].append(hs::box(sp + Vec3{0.014f, -0.022f, 0}, {0.008f, 0.005f, 0.12f}, 0.002f));
    // gear emblem
    Vec3 gp, gn;
    board(0.5f, 0.42f, gp, gn);
    const Mat4 gear = T(gp.x + 0.015f, gp.y, gp.z) * rotY(PI / 2);
    hs::Soup wheel;
    wheel.append(hs::extrude(hs::gearOutline(10, 0.112f, 0.136f), {hs::circle(0.058f, 10)}, {0.007f}, 0.0018f), gear);
    addMoving(m, TRIM, std::move(wheel), SteamMotion::Spin, {gp.x + 0.015f, gp.y, gp.z}, {1, 0, 0}, 0.5f);
    m[METAL].append(hs::cylinder(0.052f, -0.004f, 0.013f, 12, 0.003f), gear * rotX(PI / 2));
    m[GLOW].append(hs::cylinder(0.038f, 0.013f, 0.018f, 12, 0.001f), gear * rotX(PI / 2));
    m[TRIM].append(hs::cylinder(0.020f, 0.008f, 0.025f, 8, 0.003f), gear * rotX(PI / 2));
    for (float sxStrap : {-1.0f, 1.0f}) {
        std::vector<Vec3> diag;
        for (int k = 0; k <= 3; ++k) {
            const float u = 0.08f + 0.84f * float(k) / 3.0f;
            const float v = sxStrap > 0 ? (0.12f + 0.72f * float(k) / 3.0f) : (0.84f - 0.72f * float(k) / 3.0f);
            Vec3 dp, dn;
            board(u, v, dp, dn);
            diag.push_back(dp + dn * 0.0135f);
        }
        m[TRIM].append(hs::sweep(hs::roundRect(0.003f, 0.022f, 0.0f), diag, false, {1, 0, 0}));
    }
    Vec3 cp, cn;
    board(0.5f, 0.2f, cp, cn);
    steamCylinder(m, cp.x + 0.03f, cp.y, -0.13f, 0.09f, 0.017f, 0.05f);
    for (float u : {0.25f, 0.75f}) {
        Vec3 tp, tn;
        board(u, 0.93f, tp, tn);
        exhaust(m, tp + tn * 0.02f, {0.3f, 1, 0}, 0.06f, 0.011f, 0.16f);
    }
    return sx < 0 ? mirrorAcrossX(m) : m;
}

ModelParts riotShield(float sx) {
    ModelParts m;
    auto board = [](float u, float v, Vec3& p, Vec3& n) {
        const float a = (u - 0.5f) * 1.2f, b = (v - 0.5f) * 0.9f;
        n = normalize(Vec3{std::cos(a) * std::cos(b), std::sin(b) * 0.6f, std::sin(a)});
        p = Vec3{0.088f + 0.05f * (std::cos(a) * std::cos(b) - 0.8f), -0.12f + std::sin(b) / std::sin(0.45f) * 0.35f, std::sin(a) / std::sin(0.6f) * 0.23f};
    };
    m[METAL].append(hs::plate(board, 12, 12, 0.01f));
    std::vector<Vec3> rim;
    auto push = [&](float u, float v) {
        Vec3 p, n;
        board(u, v, p, n);
        rim.push_back(p + n * 0.005f);
    };
    for (int k = 0; k < 12; ++k) push(float(k) / 12, 0);
    for (int k = 0; k < 12; ++k) push(1, float(k) / 12);
    for (int k = 0; k < 12; ++k) push(1 - float(k) / 12, 1);
    for (int k = 0; k < 12; ++k) push(0, 1 - float(k) / 12);
    m[TRIM].append(hs::sweep(hs::circle(0.009f, 7), rim, true, {1, 0, 0}));
    Vec3 sp, sn;
    board(0.5f, 0.82f, sp, sn);
    m[GLOW].append(hs::box(sp + sn * 0.006f, {0.004f, 0.014f, 0.09f}, 0.002f));
    for (Vec2 uv : {Vec2{0.15f, 0.15f}, Vec2{0.85f, 0.15f}, Vec2{0.15f, 0.85f}, Vec2{0.85f, 0.85f}}) {
        Vec3 p, n;
        board(uv.x, uv.y, p, n);
        m[TRIM].append(hs::rivet(p + n * 0.01f, n, 0.009f));
    }
    return sx < 0 ? mirrorAcrossX(m) : m;
}

int weaponSlotForMaterial(const std::string& name) {
    std::string low = name;
    for (char& ch : low) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    if (low.find("trim") != std::string::npos || low.find("brass") != std::string::npos || low.find("gold") != std::string::npos) return TRIM;
    if (low.find("leather") != std::string::npos || low.find("wood") != std::string::npos) return LEATHER;
    if (low.find("glow") != std::string::npos || low.find("aether") != std::string::npos || low.find("ember") != std::string::npos) return GLOW;
    if (low.find("cloth2") != std::string::npos) return CLOTH2;
    if (low.find("cloth") != std::string::npos) return CLOTH;
    return METAL;
}

const std::vector<mm::GlbPrimitive>& cachedWeaponGlb(const char* relPath) {
    static std::mutex mu;
    static std::unordered_map<std::string, std::vector<mm::GlbPrimitive>> cache;
    std::lock_guard<std::mutex> lock(mu);
    auto it = cache.find(relPath);
    if (it != cache.end()) return it->second;
    std::vector<mm::GlbPrimitive> prims;
    const std::string full = resolveAssetPath(relPath);
    if (!full.empty()) mm::loadGlbPrimitives(full, prims);
    return cache.emplace(relPath, std::move(prims)).first->second;
}

void applyWeaponGlbOverride(const char* relPath, ModelParts& m) {
    const std::vector<mm::GlbPrimitive>& prims = cachedWeaponGlb(relPath);
    if (prims.empty()) return;
    for (hs::Soup& s : m.slot) s = hs::Soup{};
    for (const mm::GlbPrimitive& prim : prims) {
        if (prim.mesh.indices.empty()) continue;
        hs::Soup& dst = m[weaponSlotForMaterial(prim.materialName)];
        const uint32_t base = uint32_t(dst.p.size());
        dst.p.reserve(dst.p.size() + prim.mesh.vertices.size());
        for (const mm::MeshVertex& v : prim.mesh.vertices) dst.p.push_back({v.px, v.py, v.pz});
        dst.idx.reserve(dst.idx.size() + prim.mesh.indices.size());
        for (uint32_t i : prim.mesh.indices) dst.idx.push_back(base + i);
    }
}

}  // namespace

const char* weaponAssetName(Weapon w) {
    switch (w) {
        case Weapon::Sabre: return "sabre";
        case Weapon::Cleaver: return "cleaver";
        case Weapon::Hammer: return "steam_hammer";
        case Weapon::LanternStaff: return "lantern_staff";
        case Weapon::Rifle: return "rifle";
        case Weapon::GreatKatana: return "great_katana";
        default: return nullptr;
    }
}

const char* offhandAssetName(Offhand o) {
    switch (o) {
        case Offhand::RiotShield: return "riot_shield";
        case Offhand::Cleaver: return "cleaver";
        case Offhand::TowerShield: return "tower_shield";
        default: return nullptr;
    }
}

bool weaponFromAsset(Weapon w) { return assetNamed(weaponAssetName(w)) != nullptr; }

bool offhandFromAsset(Offhand o) { return assetNamed(offhandAssetName(o)) != nullptr; }

ModelParts modelRelicOrnament(const std::string& name) {
    const std::string path = "relics/" + name + ".mmm";
    const std::optional<ModelAsset>& asset = cachedModelAsset(path);
    return asset ? partsFromAsset(*asset) : ModelParts{};
}

ModelParts modelWeapon(Weapon w, const char* set) {
    const auto* asset = setAssetNamed(set, weaponAssetName(w));
    return asset ? partsFromAsset(**asset) : modelWeapon(w);
}

ModelParts modelOffhand(Offhand o, const char* set) {
    const auto* asset = setAssetNamed(set, offhandAssetName(o));
    return asset ? partsFromAsset(**asset) : modelOffhand(o);
}

ModelParts modelWeapon(Weapon w) {
    if (const auto* asset = assetNamed(weaponAssetName(w))) return partsFromAsset(**asset);
    ModelParts m;
    switch (w) {
        case Weapon::Sabre:
            m = sabre();
            applyWeaponGlbOverride("models/weapons/sabre.glb", m);
            return m;
        case Weapon::Cleaver:
            m = cleaver();
            applyWeaponGlbOverride("models/weapons/cleaver.glb", m);
            return m;
        case Weapon::Hammer:
            m = steamHammer();
            applyWeaponGlbOverride("models/weapons/hammer.glb", m);
            return m;
        case Weapon::LanternStaff:
            m = lanternStaff();
            applyWeaponGlbOverride("models/weapons/lantern_staff.glb", m);
            return m;
        case Weapon::Rifle:
            m = steamRifle();
            applyWeaponGlbOverride("models/weapons/rifle.glb", m);
            return m;
        default: return m;
    }
}

ModelParts modelOffhand(Offhand o, float sx) {
    if (const auto* asset = assetNamed(offhandAssetName(o))) {
        const ModelParts m = partsFromAsset(**asset);
        return sx < 0 ? mirrorAcrossX(m) : m;
    }
    ModelParts m;
    switch (o) {
        case Offhand::RiotShield: return riotShield(sx);
        case Offhand::Cleaver:
            m = cleaver();
            applyWeaponGlbOverride("models/weapons/cleaver.glb", m);
            return m;
        case Offhand::TowerShield:
            m = towerShield(1.0f);
            applyWeaponGlbOverride("models/weapons/tower_shield.glb", m);
            if (sx < 0) {
                const Mat4 mirror = Mat4::scale({-1, 1, 1});
                ModelParts mm;
                for (int s = 0; s < SLOT_COUNT; ++s) mm[s].append(m[s], mirror);
                for (MovingPart mp : m.moving) {
                    hs::Soup soup;
                    soup.append(mp.soup, mirror);
                    mp.soup = std::move(soup);
                    mp.pivot.x = -mp.pivot.x, mp.axis.x = -mp.axis.x;
                    mm.moving.push_back(std::move(mp));
                }
                for (VentSpec v : m.vents) {
                    v.pos.x = -v.pos.x, v.dir.x = -v.dir.x;
                    mm.vents.push_back(v);
                }
                return mm;
            }
            return m;
        default: return m;
    }
}

}  // namespace game
