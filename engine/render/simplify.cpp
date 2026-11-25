#include "engine/render/simplify.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <queue>

namespace mm {

namespace {
/** Symmetric 4x4 quadric (upper triangle). */
/** Area-weighted symmetric 4x4 quadric (upper triangle); eval() is the mean squared plane distance. */
struct Quadric {
    double q[10] = {};
    double area = 0;
    void addPlane(double a, double b, double c, double d, double w) {
        const double v[4] = {a, b, c, d};
        int k = 0;
        for (int i = 0; i < 4; ++i)
            for (int j = i; j < 4; ++j) q[k++] += w * v[i] * v[j];
        area += w;
    }
    Quadric& operator+=(const Quadric& o) {
        for (int i = 0; i < 10; ++i) q[i] += o.q[i];
        area += o.area;
        return *this;
    }
    double eval(Vec3 p) const {
        const double x = p.x, y = p.y, z = p.z;
        const double e = q[0] * x * x + 2 * q[1] * x * y + 2 * q[2] * x * z + 2 * q[3] * x + q[4] * y * y + 2 * q[5] * y * z + 2 * q[6] * y +
                         q[7] * z * z + 2 * q[8] * z + q[9];
        return area > 0 ? std::max(e, 0.0) / area : 0.0;
    }
};

struct Candidate {
    float cost;
    uint32_t a, b, va, vb;
    Vec3 target;
    bool takesAttributesOfB;
    bool operator>(const Candidate& o) const { return cost > o.cost; }
};
}  // namespace

void simplifyMesh(std::vector<Vec3>& pos, std::vector<uint32_t>& idx, float maxError, size_t targetTriangles, std::vector<uint32_t>* inputVertexOfOutput) {
    const size_t nv = pos.size(), nf = idx.size() / 3;
    if (nf == 0) return;
    std::vector<std::array<uint32_t, 3>> faces(nf);
    std::vector<uint8_t> faceDead(nf, 0);
    std::vector<std::vector<uint32_t>> vf(nv);
    std::vector<Quadric> Q(nv);
    for (size_t f = 0; f < nf; ++f) {
        faces[f] = {idx[f * 3], idx[f * 3 + 1], idx[f * 3 + 2]};
        Vec3 n = cross(pos[faces[f][1]] - pos[faces[f][0]], pos[faces[f][2]] - pos[faces[f][0]]);
        const float len = length(n);
        if (len < 1e-12f) continue;
        n = n * (1.0f / len);
        const double d = -double(dot(n, pos[faces[f][0]]));
        for (uint32_t v : faces[f]) {
            vf[v].push_back(uint32_t(f));
            Q[v].addPlane(n.x, n.y, n.z, d, 0.5 * double(len));
        }
    }
    // vertices on open boundaries (edges with a single face) are locked
    std::vector<uint8_t> locked(nv, 0), alive(nv, 1);
    {
        std::vector<uint64_t> edges;
        edges.reserve(nf * 3);
        for (const auto& f : faces)
            for (int e = 0; e < 3; ++e) {
                const uint32_t a = f[size_t(e)], b = f[size_t((e + 1) % 3)];
                edges.push_back(uint64_t(std::min(a, b)) << 32 | std::max(a, b));
            }
        std::sort(edges.begin(), edges.end());
        for (size_t i = 0; i < edges.size();) {
            size_t j = i;
            while (j < edges.size() && edges[j] == edges[i]) ++j;
            if (j - i != 2) locked[edges[i] >> 32] = locked[edges[i] & 0xffffffffu] = 1;
            i = j;
        }
    }
    std::vector<uint32_t> version(nv, 0);
    std::priority_queue<Candidate, std::vector<Candidate>, std::greater<Candidate>> heap;
    const double limit = double(maxError) * double(maxError);
    const bool keepsInputPositions = inputVertexOfOutput != nullptr;
    std::vector<uint32_t> attributeSource(nv);
    std::iota(attributeSource.begin(), attributeSource.end(), 0u);

    auto push = [&](uint32_t a, uint32_t b) {
        if (locked[a] || locked[b]) return;
        Quadric q = Q[a];
        q += Q[b];
        const Vec3 candidates[3] = {pos[a], pos[b], (pos[a] + pos[b]) * 0.5f};
        const int candidateCount = keepsInputPositions ? 2 : 3;
        double best = 1e30;
        int bestCandidate = 0;
        for (int k = 0; k < candidateCount; ++k) {
            const double e = q.eval(candidates[k]);
            if (e < best) best = e, bestCandidate = k;
        }
        if (best > limit) return;
        heap.push({float(best), a, b, version[a], version[b], candidates[bestCandidate], bestCandidate == 1});
    };
    for (const auto& f : faces)
        for (int e = 0; e < 3; ++e) {
            const uint32_t a = f[size_t(e)], b = f[size_t((e + 1) % 3)];
            if (a < b) push(a, b);
        }

    size_t liveFaces = nf;
    std::vector<uint32_t> na, nb;
    auto neighbours = [&](uint32_t v, std::vector<uint32_t>& out) {
        out.clear();
        for (uint32_t f : vf[v])
            if (!faceDead[f])
                for (uint32_t u : faces[f])
                    if (u != v) out.push_back(u);
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
    };
    while (!heap.empty() && liveFaces > targetTriangles) {
        const Candidate c = heap.top();
        heap.pop();
        if (!alive[c.a] || !alive[c.b] || version[c.a] != c.va || version[c.b] != c.vb) continue;
        // link condition: the edge's endpoints may only share the two opposite vertices
        neighbours(c.a, na);
        neighbours(c.b, nb);
        size_t common = 0, shared = 0;
        for (size_t i = 0, j = 0; i < na.size() && j < nb.size();) {
            if (na[i] == nb[j]) ++common, ++i, ++j;
            else if (na[i] < nb[j]) ++i;
            else ++j;
        }
        for (uint32_t f : vf[c.a])
            if (!faceDead[f] && (faces[f][0] == c.b || faces[f][1] == c.b || faces[f][2] == c.b)) ++shared;
        if (shared != 2 || common != 2) continue;
        // no face may flip or collapse to a sliver
        bool ok = true;
        for (uint32_t v : {c.a, c.b}) {
            for (uint32_t f : vf[v]) {
                if (faceDead[f]) continue;
                const auto& t = faces[f];
                if ((t[0] == c.a || t[1] == c.a || t[2] == c.a) && (t[0] == c.b || t[1] == c.b || t[2] == c.b)) continue;
                Vec3 p[3], q[3];
                for (int k = 0; k < 3; ++k) {
                    p[k] = pos[t[size_t(k)]];
                    q[k] = t[size_t(k)] == v ? c.target : p[k];
                }
                const Vec3 n0 = cross(p[1] - p[0], p[2] - p[0]), n1 = cross(q[1] - q[0], q[2] - q[0]);
                const float l0 = length(n0), l1 = length(n1);
                if (l1 < 1e-12f || dot(n0, n1) < 0.25f * l0 * l1) { ok = false; break; }
            }
            if (!ok) break;
        }
        if (!ok) continue;
        // collapse b into a
        pos[c.a] = c.target;
        if (c.takesAttributesOfB) attributeSource[c.a] = attributeSource[c.b];
        Q[c.a] += Q[c.b];
        for (uint32_t f : vf[c.b]) {
            if (faceDead[f]) continue;
            auto& t = faces[f];
            if (t[0] == c.a || t[1] == c.a || t[2] == c.a) {
                faceDead[f] = 1;
                --liveFaces;
                continue;
            }
            for (uint32_t& u : t)
                if (u == c.b) u = c.a;
            vf[c.a].push_back(f);
        }
        alive[c.b] = 0;
        vf[c.b].clear();
        std::erase_if(vf[c.a], [&](uint32_t f) { return faceDead[f] != 0; });
        ++version[c.a];
        neighbours(c.a, na);
        for (uint32_t u : na) push(std::min(c.a, u), std::max(c.a, u));
    }

    // compact
    std::vector<uint32_t> remap(nv, UINT32_MAX);
    std::vector<Vec3> outPos;
    std::vector<uint32_t> outIdx;
    if (inputVertexOfOutput) inputVertexOfOutput->clear();
    for (size_t f = 0; f < nf; ++f) {
        if (faceDead[f]) continue;
        for (uint32_t v : faces[f]) {
            if (remap[v] == UINT32_MAX) {
                remap[v] = uint32_t(outPos.size());
                outPos.push_back(pos[v]);
                if (inputVertexOfOutput) inputVertexOfOutput->push_back(attributeSource[v]);
            }
            outIdx.push_back(remap[v]);
        }
    }
    pos = std::move(outPos);
    idx = std::move(outIdx);
}

}  // namespace mm
