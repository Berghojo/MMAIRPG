#include "game/content/humanbody.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <map>
#include <tuple>
#include <string>
#include <unordered_map>

#include "engine/core/bytes.hpp"
#include "engine/core/math.hpp"
#include "game/content/characters.hpp"
#include "game/content/humanface.hpp"
#include "game/content/model_asset.hpp"
#include "game/sim/character.hpp"
#include "game/content/hand_grip.hpp"

#ifndef MM_SOURCE_ASSETS
#define MM_SOURCE_ASSETS "assets"
#endif

namespace game {
using namespace mm;

namespace {

constexpr float DELTA_UNIT = 1.0f / 50000.0f;
constexpr float MASCULINE_TAPER = 1.25f;
constexpr float BREAST_FIRMNESS = 1.0f;
constexpr float BUST_LIFT = 0.028f;
constexpr Vec3 BUST_LIFT_REACH{0.08f, 0.11f, 0.1f};
constexpr float BUST_TISSUE_DEPTH = 0.07f;
constexpr float BUST_RADIUS = 0.082f, BUST_ROUNDING = 0.52f, BUST_ROUND_REACH = 1.85f;
constexpr float BUST_SHAPED_FROM_CHEST = 0.2f, BUST_FULLY_SHAPED_CHEST = 0.4f;
constexpr float SHOULDER_NARROWING_FROM = 0.35f;

float bustFront(float dz) { return std::clamp((dz + BUST_TISSUE_DEPTH) / BUST_TISSUE_DEPTH, 0.0f, 1.0f); }

void roundBust(std::vector<Vec3>& p, Vec3 tip, float amount) {
    const Vec3 centre = tip - Vec3{0, 0, BUST_RADIUS};
    const float reach = BUST_RADIUS * BUST_ROUND_REACH;
    for (Vec3& v : p) {
        const Vec3 d = v - centre;
        const float dist = length(d);
        if (dist >= reach || dist < 1e-5f || d.z <= 0) continue;
        const float r = dist / reach, falloff = (1.0f - r * r) * (1.0f - r * r);
        const float facing = std::clamp(d.z / dist * 2.0f, 0.0f, 1.0f);
        v += d * ((BUST_RADIUS / dist - 1.0f) * amount * BUST_ROUNDING * falloff * facing);
    }
}

void liftBust(std::vector<Vec3>& p, Vec3 tip, float lift) {
    for (Vec3& v : p) {
        const Vec3 d = v - tip;
        const Vec3 q{d.x / BUST_LIFT_REACH.x, d.y / BUST_LIFT_REACH.y, d.z / BUST_LIFT_REACH.z};
        const float r2 = dot(q, q);
        if (r2 >= 1.0f) continue;
        v.y += lift * (1.0f - r2) * (1.0f - r2) * bustFront(d.z);
    }
}

struct Asset {
    struct Mesh {
        std::string name;
        std::vector<uint32_t> vert;
        std::vector<Vec2> uv;
        std::vector<uint32_t> idx;
    };
    struct Target {
        std::vector<uint16_t> vert;
        std::vector<int16_t> d;  // xyz per entry
    };
    std::vector<Vec3> base;
    std::vector<Mesh> meshes;
    std::vector<Target> targets;
    std::unordered_map<std::string, int> targetIndex;
    std::unordered_map<std::string, std::vector<uint16_t>> joints;
    std::vector<std::string> groups;
    std::vector<std::array<uint8_t, 8>> weights;  // 4 groups, 4 weights
    bool ok = false;

    const Mesh* mesh(const char* name) const {
        for (const Mesh& m : meshes)
            if (m.name == name) return &m;
        return nullptr;
    }
};

}  // namespace

std::string humanAssetDir() {
    const char* env = std::getenv("MM_ASSETS");
    return std::string(env && *env ? env : MM_SOURCE_ASSETS) + "/human";
}

namespace {

Asset loadAsset() {
    Asset a;
    ByteReader r(readFileBytes(humanAssetDir() + "/makehuman.mhb"));
    if (!r.magic("MMHB") || r.get<uint32_t>() != 1) return a;
    a.base.resize(r.get<uint32_t>());
    for (Vec3& v : a.base) v = {r.get<float>(), r.get<float>(), r.get<float>()};
    a.meshes.resize(r.get<uint32_t>());
    for (Asset::Mesh& m : a.meshes) {
        m.name = r.str();
        const uint32_t n = r.get<uint32_t>();
        if (!r.good()) return a;
        m.vert.resize(n);
        m.uv.resize(n);
        for (uint32_t i = 0; i < n; ++i) {
            m.vert[i] = r.get<uint32_t>();
            m.uv[i] = {r.get<float>(), r.get<float>()};
        }
        m.idx.resize(size_t(r.get<uint32_t>()) * 3);
        for (uint32_t& i : m.idx) i = r.get<uint32_t>();
    }
    a.targets.resize(r.get<uint32_t>());
    for (size_t t = 0; t < a.targets.size(); ++t) {
        Asset::Target& tg = a.targets[t];
        a.targetIndex[r.str()] = int(t);
        const uint32_t n = r.get<uint32_t>();
        if (!r.good()) return a;
        tg.vert.resize(n);
        tg.d.resize(size_t(n) * 3);
        for (uint32_t i = 0; i < n; ++i) {
            tg.vert[i] = r.get<uint16_t>();
            for (int k = 0; k < 3; ++k) tg.d[size_t(i) * 3 + size_t(k)] = r.get<int16_t>();
        }
    }
    const uint32_t nj = r.get<uint32_t>();
    for (uint32_t j = 0; j < nj && r.good(); ++j) {
        std::string name = r.str();
        std::vector<uint16_t> vs(r.get<uint8_t>());
        for (uint16_t& v : vs) v = r.get<uint16_t>();
        a.joints[name] = std::move(vs);
    }
    a.groups.resize(r.get<uint32_t>());
    for (std::string& g : a.groups) g = r.str();
    a.weights.resize(a.base.size());
    for (auto& w : a.weights)
        for (uint8_t& b : w) b = r.get<uint8_t>();
    if (!r.good()) return a;
    for (const Asset::Mesh& m : a.meshes)
        for (uint32_t v : m.vert)
            if (v >= a.base.size()) return a;
    for (const Asset::Target& t : a.targets)
        for (uint16_t v : t.vert)
            if (v >= a.base.size()) return a;
    a.ok = a.mesh("body") && a.groups.size() < 256;
    return a;
}

const Asset& asset() {
    static const Asset a = loadAsset();
    return a;
}

/** min/average/max blend weights of a 0..1 macro value (0.5 = average). */
std::array<float, 3> levels(float v) {
    const float lo = std::clamp(1 - 2 * v, 0.0f, 1.0f), hi = std::clamp(2 * v - 1, 0.0f, 1.0f);
    return {lo, 1 - lo - hi, hi};
}
constexpr const char* LEVEL[3] = {"min", "average", "max"};

Quat fromTo(Vec3 a, Vec3 b) {
    a = normalize(a);
    b = normalize(b);
    const Vec3 ax = cross(a, b);
    const float s = length(ax), c = dot(a, b);
    if (s < 1e-6f) return {};
    return Quat::axisAngle(ax, std::atan2(s, c));
}

/** Rigid re-orientation of a limb segment about its joint, stretched along the segment axis. */
struct Segment {
    Vec3 from, to, axis{0, 1, 0};
    Quat q;
    float k = 1;
    Vec3 apply(Vec3 x) const {
        Vec3 d = x - from;
        d = d + axis * (dot(axis, d) * (k - 1));
        return to + q.rotate(d);
    }
    Segment turnedAbout(Vec3 joint, const Quat& turn) const {
        Segment turned = *this;
        turned.to = joint + turn.rotate(to - joint);
        turned.q = turn * q;
        return turned;
    }
};

constexpr float DEGREE = PI / 180.0f;
constexpr int FINGERS = 5, PHALANGES = 3;
constexpr std::array<float, PHALANGES> FINGER_BENDS{47 * DEGREE, 78 * DEGREE, 52 * DEGREE}, THUMB_BENDS{0, 30 * DEGREE, 38 * DEGREE};
constexpr float FAN_CLOSES = 0.85f, FAN_CLOSED_AT = 0.25f, FINGER_FOLLOWS = 0.10f;
constexpr Vec3 THUMB_OVER_GRIP{0.90f, -0.30f, 0.22f};

using FingerJoints = std::array<Vec3, PHALANGES>;
using FingerSegments = std::array<Segment, PHALANGES>;

/** Bends one finger of a hand (palm towards `palm` * X of the hand's frame) around a grip along the hand's Z; finger 1 is the thumb. */
FingerSegments closedFinger(const Segment& hand, const Quat& handFrame, float palm, int finger, float closed, FingerJoints joints) {
    FingerSegments out;
    out.fill(hand);
    for (Vec3& joint : joints) joint = hand.apply(joint);
    const auto turnFrom = [&](size_t first, const Quat& inHand) {
        const Quat turn = handFrame * inHand * handFrame.conjugate();
        const Vec3 pivot = joints[first];
        for (size_t k = first; k < joints.size(); ++k) {
            joints[k] = pivot + turn.rotate(joints[k] - pivot);
            out[k] = out[k].turnedAbout(pivot, turn);
        }
    };
    const bool thumb = finger == 1;
    const Vec3 along = handFrame.conjugate().rotate(normalize(joints[1] - joints[0]));
    if (thumb) {
        const Vec3 across = normalize(Vec3{THUMB_OVER_GRIP.x * palm, THUMB_OVER_GRIP.y, THUMB_OVER_GRIP.z});
        turnFrom(0, Quat::slerp(Quat{}, fromTo(along, across), closed));
    } else {
        turnFrom(0, Quat::axisAngle({1, 0, 0}, std::atan2(along.z, -along.y) * FAN_CLOSES * std::min(1.0f, closed / FAN_CLOSED_AT)));
    }
    const std::array<float, PHALANGES>& bends = thumb ? THUMB_BENDS : FINGER_BENDS;
    const float more = thumb ? 1.0f : 1.0f + FINGER_FOLLOWS * float(finger - 3);
    for (size_t k = 0; k < joints.size(); ++k) turnFrom(k, Quat::axisAngle({0, 0, 1}, (thumb ? -palm : palm) * bends[k] * closed * more));
    return out;
}

/** Closest point on triangle abc to p (Ericson, Real-Time Collision Detection 5.1.5), as barycentrics. */
Vec3 closestBary(Vec3 p, Vec3 a, Vec3 b, Vec3 c) {
    const Vec3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return {1, 0, 0};
    const Vec3 bp = p - b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return {0, 1, 0};
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
        const float v = d1 / (d1 - d3);
        return {1 - v, v, 0};
    }
    const Vec3 cp = p - c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return {0, 0, 1};
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
        const float w = d2 / (d2 - d6);
        return {1 - w, 0, w};
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return {0, 1 - w, w};
    }
    const float den = 1 / (va + vb + vc);
    const float v = vb * den, w = vc * den;
    return {1 - v - w, v, w};
}

/** Signed distance from p to triangle t of the field's skin (sign from the interpolated vertex normal). */
float signedTriDist(const BodyField& f, Vec3 p, uint32_t t) {
    const uint32_t a = f.idx[t * 3], b = f.idx[t * 3 + 1], c = f.idx[t * 3 + 2];
    const Vec3 w = closestBary(p, f.pos[a], f.pos[b], f.pos[c]);
    const Vec3 q = f.pos[a] * w.x + f.pos[b] * w.y + f.pos[c] * w.z;
    const Vec3 n = f.nrm[a] * w.x + f.nrm[b] * w.y + f.nrm[c] * w.z;
    const float d = length(p - q);
    return dot(p - q, n) < 0 ? -d : d;
}

/** Cells reachable from the grid boundary without passing within one cell of the skin are outside: a few skin
 * triangles whose vertex normals disagree with their face can sign the open air as inside, and that sign floods out
 * to the grid boundary (garments wrapped from the field then fill their whole bounds). */
void outsideFromBoundary(BodyField& f) {
    const size_t n = f.dist.size();
    std::vector<uint8_t> outside(n, 0);
    std::vector<uint32_t> queue;
    auto at = [&](int i, int j, int k) { return (size_t(k) * size_t(f.ny) + size_t(j)) * size_t(f.nx) + size_t(i); };
    auto open = [&](size_t v) { return std::fabs(f.dist[v]) > f.cell; };
    for (int k = 0; k < f.nz; ++k)
        for (int j = 0; j < f.ny; ++j)
            for (int i = 0; i < f.nx; ++i) {
                if (i != 0 && j != 0 && k != 0 && i != f.nx - 1 && j != f.ny - 1 && k != f.nz - 1) continue;
                const size_t v = at(i, j, k);
                if (!open(v) || outside[v]) continue;
                outside[v] = 1;
                queue.push_back(uint32_t(v));
            }
    static constexpr int N[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (size_t qi = 0; qi < queue.size(); ++qi) {
        const uint32_t v = queue[qi];
        const int i = int(v % uint32_t(f.nx)), j = int((v / uint32_t(f.nx)) % uint32_t(f.ny)), k = int(v / uint32_t(f.nx * f.ny));
        for (const auto& o : N) {
            const int a = i + o[0], b = j + o[1], c = k + o[2];
            if (a < 0 || b < 0 || c < 0 || a >= f.nx || b >= f.ny || c >= f.nz) continue;
            const size_t u = at(a, b, c);
            if (outside[u] || !open(u)) continue;
            outside[u] = 1;
            queue.push_back(uint32_t(u));
        }
    }
    for (size_t v = 0; v < n; ++v) {
        if (!outside[v] || f.dist[v] >= 0) continue;
        if (-f.dist[v] >= f.band) f.dist[v] = f.band, f.tri[v] = BodyField::NONE;
        else f.dist[v] = -f.dist[v];
    }
}

void buildField(BodyField& f, const MeshData& m) {
    f.pos.resize(m.vertices.size());
    f.nrm.assign(m.vertices.size(), Vec3{});
    for (size_t i = 0; i < m.vertices.size(); ++i) f.pos[i] = {m.vertices[i].px, m.vertices[i].py, m.vertices[i].pz};
    f.idx = m.indices;
    f.skin = m.skin;
    // area-weighted normals, shared by vertices at the same position (UV seams)
    std::map<std::tuple<float, float, float>, Vec3> byPos;
    for (size_t t = 0; t + 2 < f.idx.size(); t += 3) {
        const Vec3 a = f.pos[f.idx[t]], b = f.pos[f.idx[t + 1]], c = f.pos[f.idx[t + 2]];
        const Vec3 n = cross(b - a, c - a);
        for (int k = 0; k < 3; ++k) {
            const Vec3 v = f.pos[f.idx[t + size_t(k)]];
            byPos[{v.x, v.y, v.z}] += n;
        }
    }
    for (size_t i = 0; i < f.pos.size(); ++i) f.nrm[i] = normalize(byPos[{f.pos[i].x, f.pos[i].y, f.pos[i].z}]);
    // per-triangle dominant bone and bounds per bone
    const size_t nt = f.idx.size() / 3;
    f.triBone.resize(nt);
    f.boneLo.fill(Vec3{1e9f, 1e9f, 1e9f});
    f.boneHi.fill(Vec3{-1e9f, -1e9f, -1e9f});
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (size_t t = 0; t < nt; ++t) {
        float bw[32] = {};
        for (int k = 0; k < 3; ++k) {
            const SkinInfluence& s = f.skin[f.idx[t * 3 + size_t(k)]];
            for (int j = 0; j < 4; ++j) bw[s.bone[j] & 31] += float(s.weight[j]);
        }
        const int b = int(std::max_element(bw, bw + 32) - bw);
        f.triBone[t] = uint8_t(b);
        for (int k = 0; k < 3; ++k) {
            const Vec3 v = f.pos[f.idx[t * 3 + size_t(k)]];
            auto grow = [&](Vec3& l, Vec3& h) {
                l = {std::min(l.x, v.x), std::min(l.y, v.y), std::min(l.z, v.z)};
                h = {std::max(h.x, v.x), std::max(h.y, v.y), std::max(h.z, v.z)};
            };
            grow(f.boneLo[size_t(b)], f.boneHi[size_t(b)]);
            grow(lo, hi);
        }
    }
    // grid over the body plus a margin for garments
    const float margin = 0.06f;
    f.lo = lo - Vec3{margin, margin, margin};
    f.nx = int(std::ceil((hi.x - lo.x + 2 * margin) / f.cell)) + 1;
    f.ny = int(std::ceil((hi.y - lo.y + 2 * margin) / f.cell)) + 1;
    f.nz = int(std::ceil((hi.z - lo.z + 2 * margin) / f.cell)) + 1;
    const size_t n = size_t(f.nx) * size_t(f.ny) * size_t(f.nz);
    f.dist.assign(n, f.band);
    f.tri.assign(n, BodyField::NONE);
    std::vector<float> d2(n, 1e30f);
    auto at = [&](int i, int j, int k) { return (size_t(k) * size_t(f.ny) + size_t(j)) * size_t(f.nx) + size_t(i); };
    auto centre = [&](int i, int j, int k) { return f.lo + Vec3{float(i), float(j), float(k)} * f.cell; };
    std::vector<uint32_t> queue;
    // seed: exact distances in the cells around every triangle
    for (size_t t = 0; t < nt; ++t) {
        const Vec3 a = f.pos[f.idx[t * 3]], b = f.pos[f.idx[t * 3 + 1]], c = f.pos[f.idx[t * 3 + 2]];
        const Vec3 tl{std::min({a.x, b.x, c.x}), std::min({a.y, b.y, c.y}), std::min({a.z, b.z, c.z})};
        const Vec3 th{std::max({a.x, b.x, c.x}), std::max({a.y, b.y, c.y}), std::max({a.z, b.z, c.z})};
        const int i0 = std::max(int(std::floor((tl.x - f.lo.x) / f.cell)) - 1, 0), i1 = std::min(int(std::ceil((th.x - f.lo.x) / f.cell)) + 1, f.nx - 1);
        const int j0 = std::max(int(std::floor((tl.y - f.lo.y) / f.cell)) - 1, 0), j1 = std::min(int(std::ceil((th.y - f.lo.y) / f.cell)) + 1, f.ny - 1);
        const int k0 = std::max(int(std::floor((tl.z - f.lo.z) / f.cell)) - 1, 0), k1 = std::min(int(std::ceil((th.z - f.lo.z) / f.cell)) + 1, f.nz - 1);
        for (int k = k0; k <= k1; ++k)
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i) {
                    const Vec3 p = centre(i, j, k);
                    const Vec3 w = closestBary(p, a, b, c);
                    const Vec3 q = a * w.x + b * w.y + c * w.z;
                    const float dd = dot(p - q, p - q);
                    const size_t v = at(i, j, k);
                    if (dd < d2[v]) {
                        if (f.tri[v] == BodyField::NONE) queue.push_back(uint32_t(v));
                        d2[v] = dd;
                        f.tri[v] = uint16_t(t);
                    }
                }
    }
    // propagate the nearest triangle: without limit inside the body, up to the band outside
    std::vector<uint8_t> queued(n, 0);
    for (uint32_t v : queue) queued[v] = 1;
    for (size_t qi = 0; qi < queue.size(); ++qi) {
        const uint32_t v = queue[qi];
        queued[v] = 0;
        const int i = int(v % uint32_t(f.nx)), j = int((v / uint32_t(f.nx)) % uint32_t(f.ny)), k = int(v / uint32_t(f.nx * f.ny));
        const uint32_t t = f.tri[v];
        static constexpr int N[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (const auto& o : N) {
            const int a = i + o[0], b = j + o[1], c = k + o[2];
            if (a < 0 || b < 0 || c < 0 || a >= f.nx || b >= f.ny || c >= f.nz) continue;
            const size_t u = at(a, b, c);
            if (f.tri[u] == t) continue;
            const Vec3 p = centre(a, b, c);
            const float sd = signedTriDist(f, p, t);
            if (sd * sd >= d2[u] || sd > f.band) continue;
            d2[u] = sd * sd;
            f.tri[u] = uint16_t(t);
            if (!queued[u]) {
                queued[u] = 1;
                queue.push_back(uint32_t(u));
            }
        }
        if (queue.size() > n * 8) break;  // safety net
    }
    for (size_t v = 0; v < n; ++v)
        if (f.tri[v] != BodyField::NONE) {
            const int i = int(v % uint32_t(f.nx)), j = int((v / uint32_t(f.nx)) % uint32_t(f.ny)), k = int(v / uint32_t(f.nx * f.ny));
            f.dist[v] = std::min(signedTriDist(f, centre(i, j, k), f.tri[v]), f.band);
        }
    outsideFromBoundary(f);
}

}  // namespace

float BodyField::sample(Vec3 p, uint32_t boneMask, float open) const {
    const Vec3 g = (p - lo) * (1.0f / cell);
    const int i = int(std::floor(g.x)), j = int(std::floor(g.y)), k = int(std::floor(g.z));
    if (i < 0 || j < 0 || k < 0 || i >= nx - 1 || j >= ny - 1 || k >= nz - 1) return band;
    const float fx = g.x - float(i), fy = g.y - float(j), fz = g.z - float(k);
    // corners on skin outside the mask count as open (the shape ends there)
    float c[8];
    for (int n = 0; n < 8; ++n) {
        const size_t v = (size_t(k + (n >> 2)) * size_t(ny) + size_t(j + ((n >> 1) & 1))) * size_t(nx) + size_t(i + (n & 1));
        float d = dist[v];
        if (tri[v] != NONE && !(boneMask & (1u << triBone[tri[v]]))) d = std::max(d, open);
        c[n] = d;
    }
    const float x00 = c[0] + (c[1] - c[0]) * fx, x10 = c[2] + (c[3] - c[2]) * fx, x01 = c[4] + (c[5] - c[4]) * fx, x11 = c[6] + (c[7] - c[6]) * fx;
    const float y0 = x00 + (x10 - x00) * fy, y1 = x01 + (x11 - x01) * fy;
    return y0 + (y1 - y0) * fz;
}

void BodyField::weights(Vec3 p, float* out, size_t bones) const {
    std::fill(out, out + bones, 0.0f);
    const Vec3 g = (p - lo) * (1.0f / cell);
    const int i = std::clamp(int(std::lround(g.x)), 0, nx - 1), j = std::clamp(int(std::lround(g.y)), 0, ny - 1),
              k = std::clamp(int(std::lround(g.z)), 0, nz - 1);
    uint16_t t = tri[(size_t(k) * size_t(ny) + size_t(j)) * size_t(nx) + size_t(i)];
    if (t == NONE) {  // beyond the band: the nearest triangle by brute force
        float best = 1e30f;
        for (size_t n = 0; n * 3 < idx.size(); ++n) {
            const Vec3 q = pos[idx[n * 3]] - p;
            if (dot(q, q) < best) best = dot(q, q), t = uint16_t(n);
        }
    }
    const uint32_t a = idx[size_t(t) * 3], b = idx[size_t(t) * 3 + 1], c = idx[size_t(t) * 3 + 2];
    const Vec3 w = closestBary(p, pos[a], pos[b], pos[c]);
    const float wv[3] = {w.x, w.y, w.z};
    const uint32_t vs[3] = {a, b, c};
    for (int n = 0; n < 3; ++n)
        for (int q = 0; q < 4; ++q) {
            const SkinInfluence& s = skin[vs[n]];
            if (s.bone[q] < bones) out[s.bone[q]] += wv[n] * float(s.weight[q]) / 255.0f;
        }
}

Vec3 BodyField::nearestSkinPoint(Vec3 p) const {
    const Vec3 g = (p - lo) * (1.0f / cell);
    const int i0 = int(std::floor(g.x)), j0 = int(std::floor(g.y)), k0 = int(std::floor(g.z));
    Vec3 nearest = p;
    float nearestDistance = std::numeric_limits<float>::max();
    for (int corner = 0; corner < 8; ++corner) {
        const int i = i0 + (corner & 1), j = j0 + ((corner >> 1) & 1), k = k0 + (corner >> 2);
        if (i < 0 || j < 0 || k < 0 || i >= nx || j >= ny || k >= nz) continue;
        const uint16_t t = tri[(size_t(k) * size_t(ny) + size_t(j)) * size_t(nx) + size_t(i)];
        if (t == NONE) continue;
        const Vec3 a = pos[idx[size_t(t) * 3]], b = pos[idx[size_t(t) * 3 + 1]], c = pos[idx[size_t(t) * 3 + 2]];
        const Vec3 w = closestBary(p, a, b, c);
        const Vec3 candidate = a * w.x + b * w.y + c * w.z;
        const float distance = dot(candidate - p, candidate - p);
        if (distance < nearestDistance) nearestDistance = distance, nearest = candidate;
    }
    return nearest;
}

void BodyField::bounds(uint32_t boneMask, Vec3& l, Vec3& h) const {
    l = {1e9f, 1e9f, 1e9f};
    h = {-1e9f, -1e9f, -1e9f};
    for (size_t b = 0; b < 32; ++b)
        if ((boneMask & (1u << b)) && boneLo[b].x <= boneHi[b].x) {
            l = {std::min(l.x, boneLo[b].x), std::min(l.y, boneLo[b].y), std::min(l.z, boneLo[b].z)};
            h = {std::max(h.x, boneHi[b].x), std::max(h.y, boneHi[b].y), std::max(h.z, boneHi[b].z)};
        }
}

bool humanBodyAvailable() { return asset().ok; }

size_t humanBodyVertexCount() { return asset().ok ? asset().mesh("body")->vert.size() : 0; }

const std::vector<uint8_t>& humanUnderwearMarks() {
    static const std::vector<uint8_t> marks = [] {
        constexpr uint32_t MAX_VERTICES = 1u << 20;
        ByteReader r(readFileBytes(humanAssetDir() + "/underwear.mhu"));
        std::vector<uint8_t> v;
        if (!r.magic("MMUW") || !r.array(v, MAX_VERTICES)) v.clear();
        return v;
    }();
    return marks;
}

std::array<float, PART_COUNT> bodyPartShares(const SkinInfluence& skin) {
    const HumanoidRig& r = humanoidRig();
    auto partOf = [&](int bone) {
        if (bone == r.neck || bone == r.head) return PART_HEAD;
        for (size_t side = 0; side < 2; ++side) {
            if (bone == r.hand[side]) return side == 0 ? PART_HAND_LEFT : PART_HAND_RIGHT;
            if (bone == r.upperArm[side] || bone == r.foreArm[side]) return side == 0 ? PART_ARM_LEFT : PART_ARM_RIGHT;
            if (bone == r.thigh[side] || bone == r.shin[side] || bone == r.foot[side]) return side == 0 ? PART_LEG_LEFT : PART_LEG_RIGHT;
        }
        return PART_TORSO;
    };
    std::array<float, PART_COUNT> share{};
    for (size_t k = 0; k < 4; ++k) share[size_t(partOf(skin.bone[k]))] += float(skin.weight[k]) / 255.0f;
    return share;
}

const char* sculptorsBodyShape() {
    const char* chosen = std::getenv("MM_HUMAN_BODY_SHAPE");
    return chosen && *chosen ? chosen : nullptr;
}

std::string humanBodyShapePath() {
    if (const char* chosen = sculptorsBodyShape()) return chosen;
    const std::string handMade = modelAssetDir() + "/bodies/human.mhc";
    std::error_code ec;
    if (std::filesystem::exists(handMade, ec)) return handMade;
    return humanAssetDir() + "/concept_fit.mhc";
}

const std::array<ConceptFit, 2>& humanConceptFit() {
    static const std::array<ConceptFit, 2> fit = [] {
        constexpr uint32_t MAX_VERTICES = 1u << 20;
        std::array<ConceptFit, 2> f;
        ByteReader r(readFileBytes(humanBodyShapePath()));
        constexpr uint32_t WITHOUT_FIGURE_PROPORTIONS = 3, WITH_FIGURE_PROPORTIONS = 4;
        if (!r.magic("MMCF")) return f;
        const uint32_t version = r.get<uint32_t>();
        if (version != WITHOUT_FIGURE_PROPORTIONS && version != WITH_FIGURE_PROPORTIONS) return f;
        const uint32_t count = r.get<uint32_t>();
        if (!r.good() || count > MAX_VERTICES) return f;
        for (ConceptFit& gender : f) {
            gender.head = {r.get<float>(), r.get<float>(), r.get<float>()};
            gender.shoulderInset = r.get<float>();
            gender.armLength = r.get<float>();
            if (version == WITH_FIGURE_PROPORTIONS) {
                gender.headScale = r.get<float>();
                gender.torsoLength = r.get<float>();
            }
            gender.offsets.resize(count);
            for (Vec3& offset : gender.offsets) offset = {r.get<float>(), r.get<float>(), r.get<float>()};
        }
        if (!r.good()) f = {};
        return f;
    }();
    return fit;
}

namespace {

void applyConceptFit(std::vector<Vec3>& posed, const std::vector<uint32_t>& bodyVertices, const float genderWeight[2]) {
    const auto& fit = humanConceptFit();
    if (fit[0].offsets.size() != bodyVertices.size()) return;
    std::vector<bool> moved(posed.size(), false);
    for (size_t i = 0; i < bodyVertices.size(); ++i) {
        const uint32_t v = bodyVertices[i];
        if (moved[v]) continue;
        moved[v] = true;
        posed[v] += fit[0].offsets[i] * genderWeight[0] + fit[1].offsets[i] * genderWeight[1];
    }
    const Vec3 head = fit[0].head * genderWeight[0] + fit[1].head * genderWeight[1];
    for (size_t v = 0; v < posed.size(); ++v)
        if (!moved[v]) posed[v] += head;
}

constexpr float HAND_LENGTH_WOMAN = 0.93f, HAND_LENGTH_MAN = 0.91f;
constexpr float LONGER_NECK_WOMAN = 0.004f, LONGER_NECK_MAN = 0.012f;
constexpr float UPRIGHT_NECK_WOMAN = 0.018f, UPRIGHT_NECK_MAN = 0.030f;

struct LimbSegment {
    Vec3 from, to;
    int bone = 0;
    float share = 1;
    bool growsFromRoot = false;
};

constexpr float UPPER_ARM_THICKNESS = 1.05f, FOREARM_THICKNESS = 1.15f;
constexpr float THIGH_THICKNESS = 0.6f, SHIN_THICKNESS = 0.35f, FOOT_THICKNESS = 0.8f;
constexpr float STRONG_HANDS = 1.25f, ARMS_FOLLOW_GIRTH = 0.68f, HAND_SWELLS_OVER = 0.045f;

struct ArmFigure {
    Vec3 shoulder, elbow, wrist;
    float length = 1, thickness = 1;

    Vec3 apply(Vec3 p, Vec3 movedShoulder) const {
        const Vec3 axis = normalize(wrist - shoulder), rel = p - shoulder;
        const Vec3 along = axis * dot(rel, axis);
        return movedShoulder + along * length + (rel - along) * thickness;
    }
};

Vec3 thickened(Vec3 p, const LimbSegment& limb, float amount) {
    constexpr float FULL_BELOW_ROOT = 0.6f;
    const Vec3 along = limb.to - limb.from, axis = normalize(along), rel = p - limb.from;
    const float reached = limb.growsFromRoot ? float(mm::smoothstep(0.0f, FULL_BELOW_ROOT * length(along), dot(rel, axis))) : 1.0f;
    return p + (rel - axis * dot(rel, axis)) * (amount * reached);
}

struct FigureProportions {
    float headScale = 1, torsoLength = 1, girth = 1, depth = 1, waist = 1, waistDepth = 1;
    float hipY = 0, neckY = 0, neckLonger = 0, neckBack = 0;
    Vec3 headJoint;

    float torsoShift(float y) const { return (std::clamp(y, hipY, neckY) - hipY) * (torsoLength - 1.0f); }
    float neckRise(float y) const { return neckLonger * float(mm::smoothstep(neckY, headJoint.y, y)); }
    Vec3 uprightNeck(float y, float headShare, float torsoShare) const {
        constexpr float STARTS_BELOW = 0.035f;
        return {0, 0, -neckBack * std::max(float(mm::smoothstep(neckY - STARTS_BELOW, headJoint.y, y)) * torsoShare, headShare)};
    }

    Vec3 widened(Vec3 p, float bodyShare) const {
        const float across = 1.0f + (girth - 1.0f) * bodyShare;
        return {p.x * across, p.y, headJoint.z + (p.z - headJoint.z) * (1.0f + (girth * depth - 1.0f) * bodyShare)};
    }

    Vec3 shallowerSeat(Vec3 p) const {
        constexpr float THIGH_LINE = 0.11f, LOWEST = -0.24f, FULL_FROM = -0.13f, FULL_TO = 0.02f, HIGHEST = 0.16f;
        const float at = p.y - hipY, broader = std::max(0.0f, 1.0f - 1.0f / (girth * depth));
        const float seat = float(mm::smoothstep(LOWEST, FULL_FROM, at)) * (1.0f - float(mm::smoothstep(FULL_TO, HIGHEST, at)));
        return {p.x, p.y, p.z + std::max(0.0f, headJoint.z - p.z - THIGH_LINE) * broader * seat};
    }

    Vec3 filledWaist(Vec3 p, float torsoShare) const {
        constexpr float LOWEST = -0.10f, FULLEST = 0.35f, HIGHEST = 0.85f;
        const float at = (p.y - hipY) / std::max(neckY - hipY, 1e-3f);
        const float fullness = float(mm::smoothstep(LOWEST, FULLEST, at)) * (1.0f - float(mm::smoothstep(FULLEST, HIGHEST, at)));
        const float across = 1.0f + (waist - 1.0f) * fullness * torsoShare, through = 1.0f + (waistDepth - 1.0f) * fullness * torsoShare;
        return {p.x * across, p.y, headJoint.z + (p.z - headJoint.z) * through};
    }

    Vec3 apply(Vec3 p, float headShare, float legShare, float armShare, float shoulderY) const {
        const float torsoShare = std::max(0.0f, 1.0f - legShare - armShare);
        const Vec3 onHead = headJoint + (p - headJoint) * headScale, filled = filledWaist(shallowerSeat(p), torsoShare);
        const Vec3 scaled = filled + (onHead - filled) * headShare;
        return widened(scaled + Vec3{0, torsoShift(p.y) * torsoShare + torsoShift(shoulderY) * armShare + std::max(neckRise(p.y) * torsoShare, neckLonger * headShare), 0}, 1.0f - headShare) + uprightNeck(p.y, headShare, torsoShare);
    }

    Vec3 shoulderMoved(Vec3 shoulder) const { return widened(shoulder + Vec3{0, torsoShift(shoulder.y), 0}, 1.0f); }
};

float weightOf(const SkinInfluence& skin, std::initializer_list<int> bones) {
    float sum = 0;
    for (int k = 0; k < 4; ++k)
        for (int bone : bones)
            if (skin.weight[k] > 0 && skin.bone[k] == bone) sum += float(skin.weight[k]) / 255.0f;
    return sum;
}

constexpr float LAYOUT_EYE_DISTANCE = 0.064f, EYE_SPACING_WIDENS_EYES = 0.0063f;

constexpr float LASH_ROOT_OVER_EYE_RADIUS = 1.04f;
constexpr float SHORTEST_LASH_SHARE = 0.42f, LONGEST_LASH_SHARE = 0.86f;

void removeLowerLashes(HumanBody& hb) {
    std::vector<uint32_t> upper;
    const auto& vertices = hb.lashes.vertices;
    const auto& indices = hb.lashes.indices;
    for (size_t t = 0; t + 2 < indices.size(); t += 3) {
        const float eyeY = hb.eyeCentre[vertices[indices[t]].px > 0 ? 0 : 1].y;
        const float meanY = (vertices[indices[t]].py + vertices[indices[t + 1]].py + vertices[indices[t + 2]].py) / 3.0f;
        if (meanY > eyeY) upper.insert(upper.end(), indices.begin() + ptrdiff_t(t), indices.begin() + ptrdiff_t(t + 3));
    }
    hb.lashes.indices = std::move(upper);
}

void shortenLashes(HumanBody& hb, const Appearance& look) {
    const float keptShare = SHORTEST_LASH_SHARE + (LONGEST_LASH_SHARE - SHORTEST_LASH_SHARE) * look.s(SL_LASHES);
    const float root = hb.eyeRadius * LASH_ROOT_OVER_EYE_RADIUS;
    for (MeshVertex& v : hb.lashes.vertices) {
        const Vec3 eye = hb.eyeCentre[v.px > 0 ? 0 : 1];
        const Vec3 fromEye = Vec3{v.px, v.py, v.pz} - eye;
        const float distance = length(fromEye);
        if (distance <= root) continue;
        const Vec3 trimmed = eye + fromEye * ((root + (distance - root) * keptShare) / distance);
        v.px = trimmed.x, v.py = trimmed.y, v.pz = trimmed.z;
    }
}

float layoutEyeDistance(const Appearance& look, float eyeDistance) {
    if (!faceCorrectiveOf(look).active()) return eyeDistance;
    return eyeDistance - EYE_SPACING_WIDENS_EYES * look.c(SL_EYE_SPACING);
}

FaceAnchors faceAnchors(const Asset& A, const std::vector<Vec3>& posed) {
    auto jointAt = [&](const char* name) {
        Vec3 sum{};
        const auto& vertices = A.joints.at(name);
        for (uint16_t v : vertices) sum += posed[v];
        return sum * (1.0f / float(vertices.size()));
    };
    Vec3 sides[2]{};
    float counts[2] = {0, 0};
    for (uint32_t v : A.mesh("eyes")->vert) {
        const size_t side = posed[v].x > 0 ? 0 : 1;
        sides[side] += posed[v];
        counts[side] += 1;
    }
    const Vec3 left = sides[0] * (1.0f / std::max(counts[0], 1.0f)), right = sides[1] * (1.0f / std::max(counts[1], 1.0f));
    return {(left + right) * 0.5f, length(left - right) * 0.5f, (jointAt("oris05____head").y + jointAt("oris01____head").y) * 0.5f};
}

}  // namespace

HumanBody buildHumanBody(const Appearance& look) {
    const Asset& A = asset();
    const HumanoidRig& rig = humanoidRig();
    HumanBody hb;

    // ---- morph: MakeHuman's macro model (gender, age, muscle, weight, proportions, breasts) + detail targets
    std::vector<Vec3> p = A.base;
    auto apply = [&](const std::string& name, float w) {
        if (std::abs(w) < 1e-4f) return;
        const auto it = A.targetIndex.find(name);
        if (it == A.targetIndex.end()) return;
        const Asset::Target& t = A.targets[size_t(it->second)];
        const float s = w * DELTA_UNIT;
        for (size_t i = 0; i < t.vert.size(); ++i)
            p[t.vert[i]] += Vec3{float(t.d[i * 3]), float(t.d[i * 3 + 1]), float(t.d[i * 3 + 2])} * s;
    };
    const float fem = std::clamp((look.s(SL_BUILD) - 0.2f) / 0.6f, 0.0f, 1.0f);
    const float gw[2] = {fem, 1 - fem};  // female, male
    const float age = 0.5f + 0.75f * std::max(look.s(SL_AGE) - 0.5f, 0.0f);  // adults: 25 .. ~75 years
    const float aw[2] = {1 - (age - 0.5f) * 2, (age - 0.5f) * 2};             // young, old
    const auto mw = levels(look.s(SL_MUSCLE)), ww = levels(look.s(SL_WEIGHT));  // full range: 0 = MakeHuman minweight (lean, concept-art builds)
    constexpr const char* GENDER[2] = {"female", "male"};
    constexpr const char* AGE[2] = {"young", "old"};
    for (const char* race : {"african", "asian", "caucasian"})
        for (int g = 0; g < 2; ++g)
            for (int ag = 0; ag < 2; ++ag) apply(std::string("race/") + race + "-" + GENDER[g] + "-" + AGE[ag], gw[g] * aw[ag] / 3.0f);
    for (int g = 0; g < 2; ++g)
        for (int ag = 0; ag < 2; ++ag)
            for (int m = 0; m < 3; ++m)
                for (int w = 0; w < 3; ++w) {
                    const std::string key = std::string(GENDER[g]) + "-" + AGE[ag] + "-" + LEVEL[m] + "muscle-" + LEVEL[w] + "weight";
                    const float k = gw[g] * aw[ag] * mw[size_t(m)] * ww[size_t(w)];
                    apply("universal/" + key, k);
                    apply("proportions/" + key, k);  // ideal proportions
                }
    // breasts: cup size from the chest slider, firm
    const auto cw = levels(0.5f + 0.5f * look.c(SL_CHEST)), fw = levels(BREAST_FIRMNESS);
    for (int ag = 0; ag < 2; ++ag)
        for (int c = 0; c < 3; ++c)
            for (int f = 0; f < 3; ++f)
                apply(std::string("breast/") + AGE[ag] + "-" + LEVEL[c] + "cup-" + LEVEL[f] + "firmness", gw[0] * aw[ag] * cw[size_t(c)] * fw[size_t(f)]);
    auto detail = [&](const char* name, float v) {
        apply(std::string(name) + (v > 0 ? "-incr" : "-decr"), std::abs(v));
    };
    struct Map {
        Slider s;
        const char* target;
        float k;
    };
    static constexpr Map MAP[] = {
        {SL_SHOULDERS, "shoulders", 0.85f}, {SL_WAIST, "waist", 1.05f}, {SL_HIPS, "hips", 0.85f}, {SL_HIPS, "buttocks", 0.65f},
        {SL_ARMS, "arms", 0.7f}, {SL_LEGS, "legs", 0.7f}, {SL_NECK, "neck", 0.7f}, {SL_HEAD, "head-horiz", 0.4f}, {SL_HEAD, "head-vert", 0.4f},
        {SL_HEAD, "head-depth", 0.4f}, {SL_FACE_WIDTH, "head-horiz", 0.5f}, {SL_FACE_LENGTH, "head-vert", 0.5f}, {SL_FOREHEAD, "forehead", 0.7f},
        {SL_JAW, "jaw", 0.7f}, {SL_JAW, "chin-width", 0.4f}, {SL_CHIN_LENGTH, "chin-length", 0.7f}, {SL_CHIN_JUT, "chin-jut", 0.7f},
        {SL_CHEEKBONES, "cheekbones", 0.8f}, {SL_CHEEKS, "cheeks", 0.7f}, {SL_BROW_HEIGHT, "brow-height", 0.7f}, {SL_BROW_DEPTH, "brow-depth", 0.7f},
        {SL_EYE_SIZE, "eye-size", 0.7f}, {SL_EYE_SPACING, "eye-spacing", 0.7f}, {SL_EYE_HEIGHT, "eye-height", 0.7f}, {SL_EYE_DEPTH, "eye-depth", 0.7f},
        {SL_EYE_TILT, "eye-tilt", 0.8f}, {SL_EYE_TILT, "eye-fold", 0.4f}, {SL_EYE_OPEN, "eye-open", 0.7f}, {SL_NOSE_LENGTH, "nose-length", 0.7f},
        {SL_NOSE_WIDTH, "nose-width", 0.7f}, {SL_NOSE_BRIDGE, "nose-bridge", 0.7f}, {SL_NOSE_TIP, "nose-tip", 0.7f},
        {SL_MOUTH_WIDTH, "mouth-width", 0.7f}, {SL_MOUTH_HEIGHT, "mouth-height", 0.7f}, {SL_LIP_UPPER, "lip-upper", 0.8f},
        {SL_LIP_LOWER, "lip-lower", 0.8f}, {SL_EAR_SIZE, "ear-size", 0.7f}, {SL_EAR_POINT, "ear-point", 0.8f},
    };
    for (const Map& m : MAP) detail(m.target, look.c(m.s) * m.k);
    detail("chest", look.c(SL_CHEST) * 0.75f * gw[1]);
    detail("torso-v", look.c(SL_CHEST) * MASCULINE_TAPER * gw[1]);
    detail("stomach", -0.45f);
    detail("nose-volume", -0.2f * fem);

    // ---- joints (bone heads of the MakeHuman rig) and the fit: hips at the rig's height, soles on the ground
    auto J = [&](const std::string& bone) {
        const auto it = A.joints.find(bone + "____head");
        Vec3 s{};
        if (it == A.joints.end() || it->second.empty()) return s;
        for (uint16_t v : it->second) s += p[v];
        return s * (1.0f / float(it->second.size()));
    };
    const Asset::Mesh& bodyMesh = *A.mesh("body");
    float sole = 1e9f;
    for (uint32_t v : bodyMesh.vert) sole = std::min(sole, p[v].y);
    const Vec3 root = J("root");
    const float hipY = (J("upperleg01.L").y + J("upperleg01.R").y) * 0.5f;
    const float hipBind = rig.skel.bones()[size_t(rig.pelvis)].offset.y + rig.skel.bones()[size_t(rig.thigh[0])].offset.y;
    const float scale = hipBind / std::max(hipY - sole, 0.1f);
    const Vec3 origin{0, sole, root.z};
    for (Vec3& v : p) v = (v - origin) * scale;
    const float fullBust = fem * std::clamp((look.c(SL_CHEST) - BUST_SHAPED_FROM_CHEST) / (BUST_FULLY_SHAPED_CHEST - BUST_SHAPED_FROM_CHEST), 0.0f, 1.0f);
    for (const char* side : {"breast.L____tail", "breast.R____tail"})
        if (const auto it = A.joints.find(side); fullBust > 0 && it != A.joints.end() && !it->second.empty()) {
            Vec3 tip{};
            for (uint16_t v : it->second) tip += p[v];
            tip = tip * (1.0f / float(it->second.size()));
            roundBust(p, tip, fullBust);
            liftBust(p, tip, BUST_LIFT * fullBust);
        }
    auto Jf = [&](const std::string& bone) { return J(bone); };  // after the fit (J reads p)

    // ---- bind-pose joint targets and limb segments
    const Pose bindRot = characterBindRotations();
    const auto& fit = humanConceptFit();
    const float shoulderInset = fit[0].shoulderInset * gw[0] + fit[1].shoulderInset * gw[1];
    const float armLength = fit[0].armLength * gw[0] + fit[1].armLength * gw[1];
    const float handLength = HAND_LENGTH_WOMAN * gw[0] + HAND_LENGTH_MAN * gw[1];
    std::vector<Vec3> target(rig.skel.size());
    std::unordered_map<std::string, Segment> seg;  // pose group -> transform (torso: identity)
    target[size_t(rig.pelvis)] = Jf("root");
    target[size_t(rig.spine)] = Jf("spine04");
    target[size_t(rig.chest)] = Jf("spine02");
    target[size_t(rig.neck)] = Jf("neck01");
    target[size_t(rig.head)] = Jf("head");
    for (int side = 0; side < 2; ++side) {
        const char* S = side == 0 ? ".L" : ".R";
        const char* s = side == 0 ? "_l" : "_r";
        const size_t si = size_t(side);
        target[size_t(rig.shoulder[si])] = Jf(std::string("clavicle") + S);
        // arm chain: straightened along the bind direction of the upper arm
        const Vec3 armDir = bindRot.rotation[size_t(rig.upperArm[si])].rotate({0, -1, 0});
        Quat q;
        Vec3 at = Jf(std::string("upperarm01") + S);
        at.x -= std::copysign(shoulderInset, at.x);
        const char* chain[4][2] = {{"upperarm01", "upperarm"}, {"lowerarm01", "forearm"}, {"wrist", "hand"}, {"finger3-1", nullptr}};
        const int armBones[3] = {rig.upperArm[si], rig.foreArm[si], rig.hand[si]};
        for (int k = 0; k < 3; ++k) {
            const Vec3 h = Jf(std::string(chain[k][0]) + S), t = Jf(std::string(chain[k + 1][0]) + S);
            q = fromTo(q.rotate(t - h), armDir) * q;
            const float stretch = armBones[k] == rig.hand[si] ? handLength : armLength;
            Segment sg{h, at, normalize(t - h), q, stretch};
            target[size_t(armBones[k])] = at;
            seg[std::string(chain[k][1]) + s] = sg;
            at = at + armDir * (length(t - h) * stretch);
        }
        const Segment hand = seg[std::string("hand") + s];
        for (int f = 1; f <= FINGERS; ++f) {
            const auto phalanx = [&](int k) { return "finger" + std::to_string(f) + "-" + std::to_string(k); };
            const FingerSegments closed = closedFinger(hand, bindRot.rotation[size_t(rig.upperArm[si])], side == 0 ? -1.0f : 1.0f, f, sculptorsBodyShape() ? 0.0f : gripOf(look)[si], {Jf(phalanx(1) + S), Jf(phalanx(2) + S), Jf(phalanx(3) + S)});
            for (int k = 1; k <= PHALANGES; ++k) seg[phalanx(k) + s] = closed[size_t(k - 1)];
        }
        // leg chain: the rig's segment lengths so that foot IK stays exact
        const Vec3 legDir = bindRot.rotation[size_t(rig.thigh[si])].rotate({0, -1, 0});
        q = {};
        at = Jf(std::string("upperleg01") + S);
        const char* legs[3][2] = {{"upperleg01", "thigh"}, {"lowerleg01", "shin"}, {"foot", nullptr}};
        const float len[2] = {rig.thighLen, rig.shinLen};
        const int legBones[2] = {rig.thigh[si], rig.shin[si]};
        for (int k = 0; k < 2; ++k) {
            const Vec3 h = Jf(std::string(legs[k][0]) + S), t = Jf(std::string(legs[k + 1][0]) + S);
            q = fromTo(q.rotate(t - h), legDir) * q;
            const float l = length(t - h);
            seg[std::string(legs[k][1]) + s] = Segment{h, at, (t - h) * (1.0f / std::max(l, 1e-5f)), q, len[k] / std::max(l, 1e-5f)};
            target[size_t(legBones[k])] = at;
            at = at + legDir * len[k];
        }
        target[size_t(rig.foot[si])] = at;
        seg[std::string("foot") + s] = Segment{Jf(std::string("foot") + S), at, {0, 1, 0}, q, 1};
    }

    // ---- pose every vertex: blend of its groups' transforms; skin weights onto our bones
    std::vector<int> groupBone(A.groups.size(), rig.head);
    std::vector<const Segment*> groupSeg(A.groups.size(), nullptr);
    for (size_t g = 0; g < A.groups.size(); ++g) {
        const std::string& n = A.groups[g];
        const int b = rig.skel.find(n);
        if (b >= 0) groupBone[g] = b;
        else if (n.rfind("finger", 0) == 0) groupBone[g] = n.back() == 'l' ? rig.hand[0] : rig.hand[1];
        const auto it = seg.find(n);
        if (it != seg.end()) groupSeg[g] = &it->second;
    }
    const float armX = 0.5f * (std::abs(Jf("upperarm01.L").x) + std::abs(Jf("upperarm01.R").x));
    const float narrowFromY = Jf("spine03").y, narrowFullY = 0.5f * (Jf("upperarm01.L").y + Jf("upperarm01.R").y);
    auto narrowShoulders = [&](Vec3 x) {
        const float across = float(mm::smoothstep(SHOULDER_NARROWING_FROM * armX, armX, std::abs(x.x)));
        const float up = float(mm::smoothstep(narrowFromY, narrowFullY, x.y));
        x.x -= std::copysign(shoulderInset * across * up, x.x);
        return x;
    };
    std::vector<Vec3> posed(p.size());
    std::vector<SkinInfluence> skin(p.size());
    for (size_t v = 0; v < p.size(); ++v) {
        const auto& w = A.weights[v];
        Vec3 acc{};
        float boneW[64] = {};
        for (int k = 0; k < 4; ++k) {
            const float wk = float(w[size_t(4 + k)]) / 255.0f;
            if (wk <= 0 || w[size_t(k)] >= A.groups.size()) continue;
            const Segment* sg = groupSeg[w[size_t(k)]];
            acc += (sg ? sg->apply(p[v]) : narrowShoulders(p[v])) * wk;
            boneW[groupBone[w[size_t(k)]]] += float(w[size_t(4 + k)]);
        }
        posed[v] = acc;
        SkinInfluence& si = skin[v];
        int n = 0, total = 0;
        for (int b = 0; b < int(rig.skel.size()) && n < 4; ++b)
            if (boneW[b] > 0) {
                si.bone[n] = uint8_t(b);
                si.weight[n] = uint8_t(std::lround(boneW[b]));
                total += si.weight[n++];
            }
        if (n == 0) si.bone[0] = uint8_t(rig.head), total = si.weight[0] = 255;
        si.weight[0] = uint8_t(si.weight[0] + (255 - total));
    }

    applyConceptFit(posed, bodyMesh.vert, gw);
    if (const FaceCorrective corrective = faceCorrectiveOf(look); corrective.active() && A.mesh("eyes"))
        refineFace(posed, skin, rig.head, faceAnchors(A, posed), corrective);

    FigureProportions figure;
    const SpeciesFigure species = sculptorsBodyShape() ? SpeciesFigure{} : speciesFigure(look.species);
    figure.girth = species.girth;
    figure.depth = species.depth;
    figure.waist = 1.0f + (species.waist - 1.0f) * gw[1];
    figure.waistDepth = species.waist;
    figure.headScale = (fit[0].headScale * gw[0] + fit[1].headScale * gw[1]) * species.head;
    figure.torsoLength = (fit[0].torsoLength * gw[0] + fit[1].torsoLength * gw[1]) * species.torso;
    figure.neckLonger = sculptorsBodyShape() ? 0.0f : LONGER_NECK_WOMAN * gw[0] + LONGER_NECK_MAN * gw[1];
    figure.neckBack = sculptorsBodyShape() ? 0.0f : UPRIGHT_NECK_WOMAN * gw[0] + UPRIGHT_NECK_MAN * gw[1];
    figure.hipY = 0.5f * (target[size_t(rig.thigh[0])].y + target[size_t(rig.thigh[1])].y);
    figure.neckY = target[size_t(rig.neck)].y;
    figure.headJoint = target[size_t(rig.head)];
    const float shoulderY = 0.5f * (target[size_t(rig.upperArm[0])].y + target[size_t(rig.upperArm[1])].y);
    std::array<ArmFigure, 2> armFigures;
    for (size_t side = 0; side < 2; ++side)
        armFigures[side] = {target[size_t(rig.upperArm[side])], target[size_t(rig.foreArm[side])], target[size_t(rig.hand[side])], species.arms, 1.0f + (species.girth - 1.0f) * ARMS_FOLLOW_GIRTH};
    for (size_t v = 0; v < posed.size(); ++v) {
        const float legs = weightOf(skin[v], {rig.thigh[0], rig.thigh[1], rig.shin[0], rig.shin[1], rig.foot[0], rig.foot[1]});
        const float arms = weightOf(skin[v], {rig.upperArm[0], rig.upperArm[1], rig.foreArm[0], rig.foreArm[1], rig.hand[0], rig.hand[1]});
        const Vec3 onTrunk = figure.apply(posed[v], weightOf(skin[v], {rig.head}), legs, arms, shoulderY);
        const ArmFigure& arm = armFigures[posed[v].x > 0 ? 0 : 1];
        posed[v] = arms > 0 ? onTrunk + (arm.apply(posed[v], figure.shoulderMoved(arm.shoulder)) - onTrunk) * arms : onTrunk;
    }
    const Vec3 mouthOnHead = figure.apply((Jf("oris05") + Jf("oris01")) * 0.5f, 1.0f, 0.0f, 0.0f, shoulderY);
    for (int bone : {rig.spine, rig.chest, rig.neck, rig.head, rig.shoulder[0], rig.shoulder[1]})
        target[size_t(bone)].y += figure.torsoShift(target[size_t(bone)].y) + (bone == rig.head ? figure.neckLonger : 0.0f);
    for (Vec3& joint : target) joint = figure.widened(joint, 1.0f);
    target[size_t(rig.head)].z -= figure.neckBack;
    for (size_t side = 0; side < 2; ++side) {
        const ArmFigure& arm = armFigures[side];
        const Vec3 shoulder = figure.shoulderMoved(arm.shoulder);
        target[size_t(rig.upperArm[side])] = shoulder;
        target[size_t(rig.foreArm[side])] = arm.apply(arm.elbow, shoulder);
        target[size_t(rig.hand[side])] = arm.apply(arm.wrist, shoulder);
    }
    if (!sculptorsBodyShape())
        for (size_t side = 0; side < 2; ++side) {
            const int foot = rig.foot[side], hand = rig.hand[side];
            const Vec3 ankle = target[size_t(foot)];
            const Quat& along = bindRot.rotation[size_t(rig.upperArm[side])];
            const Vec3 wrist = target[size_t(hand)], down = along.rotate({0, -1, 0}), grip = wrist + along.rotate(gripInPalm(int(side)));
            for (size_t v = 0; v < posed.size(); ++v) {
                posed[v] = thickened(posed[v], {ankle, ankle - Vec3{0, 1, 0}, foot}, weightOf(skin[v], {foot}) * (species.feet * STRONG_FEET - 1.0f));
                const float pastWrist = float(mm::smoothstep(-HAND_SWELLS_OVER, HAND_SWELLS_OVER, dot(posed[v] - wrist, down)));
                posed[v] += (posed[v] - grip) * (weightOf(skin[v], {hand}) * pastWrist * (species.hands * STRONG_HANDS - 1.0f));
            }
        }
    if (species.limbs != 1.0f) {
        std::vector<LimbSegment> limbs;
        const auto between = [&](int upper, int lower, float share, bool growsFromRoot) {
            limbs.push_back({target[size_t(upper)], target[size_t(lower)], upper, share, growsFromRoot});
        };
        for (size_t side = 0; side < 2; ++side) {
            between(rig.upperArm[side], rig.foreArm[side], UPPER_ARM_THICKNESS, true);
            between(rig.foreArm[side], rig.hand[side], FOREARM_THICKNESS, false);
            between(rig.thigh[side], rig.shin[side], THIGH_THICKNESS, true);
            between(rig.shin[side], rig.foot[side], SHIN_THICKNESS, false);
            const Vec3 ankle = target[size_t(rig.foot[side])];
            limbs.push_back({ankle, ankle - Vec3{0, 1, 0}, rig.foot[side], FOOT_THICKNESS});
        }
        for (size_t v = 0; v < posed.size(); ++v)
            for (const LimbSegment& limb : limbs)
                if (const float share = weightOf(skin[v], {limb.bone}); share > 0) posed[v] = thickened(posed[v], limb, share * limb.share * (species.limbs - 1.0f));
    }
    if (species.footLength != 1.0f)
        for (const int foot : rig.foot)
            for (size_t v = 0; v < posed.size(); ++v) posed[v].z += (posed[v].z - target[size_t(foot)].z) * (weightOf(skin[v], {foot}) * (species.footLength - 1.0f));

    {
        const auto& bones = rig.skel.bones();
        std::vector<Quat> world(bones.size());
        for (size_t i = 0; i < bones.size(); ++i) {
            const int par = bones[i].parent;
            world[i] = par < 0 ? bindRot.rotation[i] : world[size_t(par)] * bindRot.rotation[i];
            const Vec3 off = par < 0 ? target[i] : world[size_t(par)].conjugate().rotate(target[i] - target[size_t(par)]);
            hb.skel.add(bones[i].name, par, off);
        }
        computeWorld(hb.skel, bindRot, Mat4{}, hb.bind);
    }

    // ---- meshes: normals per source vertex (smooth across UV seams)
    auto build = [&](const Asset::Mesh* m, MeshData& out, int slot) {
        if (!m) return;
        std::unordered_map<uint32_t, Vec3> nrm;
        for (size_t t = 0; t + 2 < m->idx.size(); t += 3) {
            const uint32_t a = m->vert[m->idx[t]], b = m->vert[m->idx[t + 1]], c = m->vert[m->idx[t + 2]];
            const Vec3 fn = cross(posed[b] - posed[a], posed[c] - posed[a]);
            nrm[a] += fn, nrm[b] += fn, nrm[c] += fn;
        }
        for (size_t i = 0; i < m->vert.size(); ++i) {
            const uint32_t v = m->vert[i];
            out.vertex(posed[v], nrm[v], m->uv[i].x, m->uv[i].y, uint8_t(slot));
            out.skin.push_back(skin[v]);
        }
        out.indices = m->idx;
    };
    build(A.mesh("body"), hb.body, SKIN);
    build(A.mesh("lashes"), hb.lashes, LASH);
    {  // lash cards are seen from both sides (cut out by the strand texture): add the back faces
        MeshData& l = hb.lashes;
        const size_t nv = l.vertices.size(), ni = l.indices.size();
        for (size_t i = 0; i < nv; ++i) {
            MeshVertex v = l.vertices[i];
            uint32_t n = 0;  // negate the three 10-bit two's complement components
            for (int k = 0; k < 3; ++k) n |= ((0x400u - ((v.normal >> (10 * k)) & 0x3ffu)) & 0x3ffu) << (10 * k);
            v.normal = n;
            l.vertices.push_back(v);
            l.skin.push_back(l.skin[i]);
        }
        for (size_t t = 0; t + 2 < ni; t += 3)
            for (int k : {0, 2, 1}) l.indices.push_back(l.indices[t + size_t(k)] + uint32_t(nv));
    }
    // eyes: UV = position in the eye's front plane / radius (iris and pupil are shaded from it)
    if (const Asset::Mesh* m = A.mesh("eyes")) {
        build(m, hb.eyes, EYES);
        float rs[2] = {0, 0}, ns[2] = {0, 0};
        Vec3 cs[2] = {{}, {}};
        for (const MeshVertex& mv : hb.eyes.vertices) {
            const int s = mv.px > 0 ? 0 : 1;
            cs[s] += Vec3{mv.px, mv.py, mv.pz};
            ns[s] += 1;
        }
        for (int s = 0; s < 2; ++s) hb.eyeCentre[size_t(s)] = cs[s] * (1.0f / std::max(ns[s], 1.0f));
        for (const MeshVertex& mv : hb.eyes.vertices) {
            const int s = mv.px > 0 ? 0 : 1;
            rs[s] = std::max(rs[s], length(Vec3{mv.px, mv.py, mv.pz} - hb.eyeCentre[size_t(s)]));
        }
        hb.eyeRadius = (rs[0] + rs[1]) * 0.5f;
        removeLowerLashes(hb);
        shortenLashes(hb, look);
        for (MeshVertex& mv : hb.eyes.vertices) {
            const Vec3 rel = Vec3{mv.px, mv.py, mv.pz} - hb.eyeCentre[mv.px > 0 ? 0 : 1];
            mv.u = rel.x / hb.eyeRadius;
            mv.v = rel.z > 0 ? rel.y / hb.eyeRadius : 1.0f;  // the back of the eyeball is plain sclera
        }
    }
    buildField(hb.field, hb.body);
    // head fit: landmarks of the sculptor's head layout onto this head (head-local, the head is unrotated)
    {
        const Vec3 hj = target[size_t(rig.head)];
        hb.eyeMid = (hb.eyeCentre[0] + hb.eyeCentre[1]) * 0.5f - hj;
        const Vec3 mouth = mouthOnHead - hj;
        float crown = 0, back = 0, lipFront = 0;
        for (size_t i = 0; i < hb.body.vertices.size(); ++i) {
            if (hb.body.skin[i].bone[0] != rig.head) continue;
            const MeshVertex& mv = hb.body.vertices[i];
            const Vec3 l = Vec3{mv.px, mv.py, mv.pz} - hj;
            crown = std::max(crown, l.y);
            if (l.y > hb.eyeMid.y) back = std::min(back, l.z);
            if (std::abs(l.x) < 0.006f && std::abs(l.y - mouth.y) < 0.006f) lipFront = std::max(lipFront, l.z);
        }
        hb.sx = layoutEyeDistance(look, length(hb.eyeCentre[0] - hb.eyeCentre[1])) / LAYOUT_EYE_DISTANCE;
        hb.syUp = (crown - hb.eyeMid.y) / (0.208f - 0.1f);
        hb.syLow = (hb.eyeMid.y - mouth.y) / (0.1f - 0.028f);
        hb.szFront = std::clamp((lipFront - hb.eyeMid.z) / (0.0985f - 0.078f), 0.8f, 2.5f);
        hb.szBack = (hb.eyeMid.z - back) / (0.078f + 0.12f);
    }
    return hb;
}

}  // namespace game
