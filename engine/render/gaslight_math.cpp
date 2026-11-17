#include "engine/render/gaslight_math.hpp"

#include <algorithm>
#include <cmath>

namespace mm {

float ClusterGrid::sliceCoord(float z) const {
    const float first = sliceStart(1);
    if (z < first) return std::max(z, 0.0f) / first;
    return std::log2(z / near) * float(nz) / std::log2(far / near);
}

int ClusterGrid::slice(float z) const {
    if (z >= far) return -1;
    return std::clamp(int(std::floor(sliceCoord(z))), 0, nz - 1);
}

float ClusterGrid::sliceStart(int k) const {
    if (k <= 0) return 0.0f;
    return near * std::pow(far / near, float(k) / float(nz));
}

void ClusterGrid::aabb(int x, int y, int z, float p00, float p11, Vec3& lo, Vec3& hi) const {
    const float d0 = sliceStart(z), d1 = sliceStart(z + 1);
    // tile bounds in NDC; a view-space point at depth d projects to ndc = (x * p00 / d, y * p11 / d)
    const float x0 = float(x) / float(nx) * 2 - 1, x1 = float(x + 1) / float(nx) * 2 - 1;
    const float y0 = float(y) / float(ny) * 2 - 1, y1 = float(y + 1) / float(ny) * 2 - 1;
    lo = {1e30f, 1e30f, -d1};
    hi = {-1e30f, -1e30f, -d0};
    for (float d : {d0, d1})
        for (float nxv : {x0, x1})
            for (float nyv : {y0, y1}) {
                lo.x = std::min(lo.x, nxv * d / p00);
                hi.x = std::max(hi.x, nxv * d / p00);
                lo.y = std::min(lo.y, nyv * d / p11);
                hi.y = std::max(hi.y, nyv * d / p11);
            }
}

bool sphereIntersectsAabb(Vec3 c, float r, Vec3 lo, Vec3 hi) {
    const float dx = std::max({lo.x - c.x, 0.0f, c.x - hi.x});
    const float dy = std::max({lo.y - c.y, 0.0f, c.y - hi.y});
    const float dz = std::max({lo.z - c.z, 0.0f, c.z - hi.z});
    return dx * dx + dy * dy + dz * dz <= r * r;
}

int packClusterList(const std::vector<uint32_t>& indices, uint32_t* list, int stride) {
    const int n = std::min(int(indices.size()), clusterMaxLights(stride));
    for (int i = 0; i < n; ++i) {
        const uint32_t idx = indices[size_t(i)] & 0xFFFFu;
        if ((i & 1) == 0) list[1 + i / 2] = idx;
        else list[1 + i / 2] |= idx << 16;
    }
    list[0] = uint32_t(n);
    return n;
}

float lightAttenuation(float dist, float radius) {
    if (!(radius > 0.0f)) return 0.0f;
    const float d2 = dist * dist, x = d2 / (radius * radius);
    float win = std::max(1.0f - x * x, 0.0f);
    win *= win;
    return win / (d2 + LIGHT_SOFT2);
}

uint32_t gasHash(uint32_t x) {
    const uint32_t s = x * 747796405u + 2891336453u;
    const uint32_t w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
    return (w >> 22u) ^ w;
}

SteamSpawn steamSpawn(const SteamEmitter& e, uint32_t slot, uint32_t cycle) {
    const uint32_t h0 = gasHash(slot * 0x9E3779B9u ^ gasHash(cycle + 0x68bc21ebu));
    auto r = [&](uint32_t i) { return float(gasHash(h0 + i) >> 8) * (1.0f / 16777216.0f); };
    const Vec3 d = normalize(e.dir);
    const Vec3 t = normalize(cross(d, std::abs(d.y) < 0.95f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}));
    const Vec3 b = cross(d, t);
    const float a = r(0) * 6.2831853f, rad = std::sqrt(r(1)) * e.size * 0.5f;
    SteamSpawn s;
    s.pos = e.pos + (t * std::cos(a) + b * std::sin(a)) * rad;
    s.vel = d * (1.6f + 1.2f * r(2)) + t * (0.5f * (r(3) - 0.5f)) + b * (0.5f * (r(4) - 0.5f));
    s.life = STEAM_LIFE * (0.7f + 0.6f * r(5));
    s.size = e.size * (0.8f + 0.4f * r(6));
    return s;
}

std::vector<int> steamSlots(const std::vector<SteamEmitter>& emitters, int pool) {
    std::vector<int> n;
    long total = 0;
    for (const SteamEmitter& e : emitters) {
        n.push_back(e.rate > 0 ? std::max(1, int(std::lround(e.rate * STEAM_LIFE))) : 0);
        total += n.back();
    }
    if (total > pool && total > 0) {
        const double k = double(pool) / double(total);
        for (int& c : n) c = int(std::floor(double(c) * k));
    }
    return n;
}

}  // namespace mm
