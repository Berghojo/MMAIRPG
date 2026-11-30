#include "engine/world/mesh_collision.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace mm {

namespace {

Vec3 vMin(Vec3 a, Vec3 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Vec3 vMax(Vec3 a, Vec3 b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

bool rayBox(Vec3 o, Vec3 invDir, Vec3 bmin, Vec3 bmax, float maxT) {
    float tmin = 0.0f, tmax = maxT;
    const float* od = &o.x;
    const float* id = &invDir.x;
    const float* mn = &bmin.x;
    const float* mx = &bmax.x;
    for (int i = 0; i < 3; ++i) {
        float t1 = (mn[i] - od[i]) * id[i];
        float t2 = (mx[i] - od[i]) * id[i];
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }
    return true;
}

bool rayTriangle(Vec3 o, Vec3 d, Vec3 a, Vec3 b, Vec3 c, float& t) {
    const Vec3 e1 = b - a;
    const Vec3 e2 = c - a;
    const Vec3 p = cross(d, e2);
    const float det = dot(e1, p);
    if (std::abs(det) < 1e-7f) return false;
    const float invDet = 1.0f / det;
    const Vec3 s = o - a;
    const float u = invDet * dot(s, p);
    if (u < -1e-5f || u > 1.0f + 1e-5f) return false;
    const Vec3 q = cross(s, e1);
    const float v = invDet * dot(d, q);
    if (v < -1e-5f || u + v > 1.0f + 1e-5f) return false;
    const float tt = invDet * dot(e2, q);
    if (tt < 0.0f) return false;
    t = tt;
    return true;
}

Vec3 closestPointOnTri(Vec3 p, Vec3 a, Vec3 b, Vec3 c) {
    const Vec3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;

    const Vec3 bp = p - b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;

    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float v = d1 / (d1 - d3);
        return a + ab * v;
    }

    const Vec3 cp = p - c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;

    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float w = d2 / (d2 - d6);
        return a + ac * w;
    }

    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return b + (c - b) * w;
    }

    const float denom = 1.0f / (va + vb + vc);
    const float v = vb * denom;
    const float w = vc * denom;
    return a + ab * v + ac * w;
}

}  // namespace

void MeshCollisionBvh::clear() {
    tris_.clear();
    indices_.clear();
    nodes_.clear();
}

void MeshCollisionBvh::addMesh(const MeshData& mesh, const Mat4& xform, uint8_t flags) {
    const size_t nIdx = mesh.indices.size();
    for (size_t i = 0; i + 2 < nIdx; i += 3) {
        const uint32_t i0 = mesh.indices[i];
        const uint32_t i1 = mesh.indices[i + 1];
        const uint32_t i2 = mesh.indices[i + 2];
        if (i0 >= mesh.vertices.size() || i1 >= mesh.vertices.size() || i2 >= mesh.vertices.size()) continue;
        CollisionTri t;
        const MeshVertex& v0 = mesh.vertices[i0];
        const MeshVertex& v1 = mesh.vertices[i1];
        const MeshVertex& v2 = mesh.vertices[i2];
        t.a = xform.transformPoint({v0.px, v0.py, v0.pz});
        t.b = xform.transformPoint({v1.px, v1.py, v1.pz});
        t.c = xform.transformPoint({v2.px, v2.py, v2.pz});
        const Vec3 cr = cross(t.b - t.a, t.c - t.a);
        const float l2 = dot(cr, cr);
        if (l2 < 1e-10f) continue;
        t.normal = cr / std::sqrt(l2);
        t.bmin = vMin(t.a, vMin(t.b, t.c));
        t.bmax = vMax(t.a, vMax(t.b, t.c));
        t.flags = flags;
        tris_.push_back(t);
    }
}

void MeshCollisionBvh::build() {
    nodes_.clear();
    indices_.resize(tris_.size());
    std::iota(indices_.begin(), indices_.end(), 0);
    if (!tris_.empty()) {
        nodes_.reserve(tris_.size() * 2);
        buildRange(0, int(tris_.size()));
    }
}

int MeshCollisionBvh::buildRange(int begin, int end) {
    const int nodeIdx = int(nodes_.size());
    nodes_.push_back({});
    Vec3 mn{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Vec3 mx{-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
    for (int i = begin; i < end; ++i) {
        const CollisionTri& t = tris_[size_t(indices_[size_t(i)])];
        mn = vMin(mn, t.bmin);
        mx = vMax(mx, t.bmax);
    }
    nodes_[size_t(nodeIdx)].bmin = mn;
    nodes_[size_t(nodeIdx)].bmax = mx;

    const int n = end - begin;
    if (n <= 8) {
        nodes_[size_t(nodeIdx)].first = begin;
        nodes_[size_t(nodeIdx)].count = n;
        return nodeIdx;
    }

    const Vec3 ext = mx - mn;
    int axis = 0;
    if (ext.y > ext.x && ext.y >= ext.z) axis = 1;
    else if (ext.z > ext.x) axis = 2;

    const int mid = begin + n / 2;
    auto axisCenter = [&](int idx) {
        const CollisionTri& t = tris_[size_t(idx)];
        const float* pmin = &t.bmin.x;
        const float* pmax = &t.bmax.x;
        return (pmin[axis] + pmax[axis]) * 0.5f;
    };
    std::nth_element(indices_.begin() + begin, indices_.begin() + mid, indices_.begin() + end,
                     [&](int a, int b) { return axisCenter(a) < axisCenter(b); });

    const int left = buildRange(begin, mid);
    const int right = buildRange(mid, end);
    nodes_[size_t(nodeIdx)].left = left;
    nodes_[size_t(nodeIdx)].right = right;
    return nodeIdx;
}

bool MeshCollisionBvh::groundHeight(float x, float z, float refY, float maxStepUp, float& outY, Vec3* outNormal) const {
    if (nodes_.empty()) return false;
    const float ceilY = refY > -1e8f ? refY + maxStepUp : nodes_[0].bmax.y + 10.0f;
    float bestY = -std::numeric_limits<float>::max();
    Vec3 bestN{0, 1, 0};
    bool hit = false;

    int stack[64];
    int sp = 0;
    stack[sp++] = 0;
    while (sp > 0) {
        const CollisionNode& nd = nodes_[size_t(stack[--sp])];
        if (x < nd.bmin.x - 1e-4f || x > nd.bmax.x + 1e-4f || z < nd.bmin.z - 1e-4f || z > nd.bmax.z + 1e-4f) continue;
        if (nd.bmin.y > ceilY || nd.bmax.y < bestY) continue;
        if (nd.count > 0) {
            for (int k = 0; k < nd.count; ++k) {
                const CollisionTri& t = tris_[size_t(indices_[size_t(nd.first + k)])];
                if ((t.flags & COL_WALKABLE) == 0 || t.normal.y < 0.55f) continue;
                if (x < t.bmin.x - 1e-4f || x > t.bmax.x + 1e-4f || z < t.bmin.z - 1e-4f || z > t.bmax.z + 1e-4f) continue;
                const float dx0 = t.b.x - t.a.x, dz0 = t.b.z - t.a.z;
                const float dx1 = t.c.x - t.a.x, dz1 = t.c.z - t.a.z;
                const float det = dx0 * dz1 - dx1 * dz0;
                if (std::abs(det) < 1e-7f) continue;
                const float rx = x - t.a.x, rz = z - t.a.z;
                const float u = (rx * dz1 - rz * dx1) / det;
                const float v = (dx0 * rz - dz0 * rx) / det;
                if (u < -1e-4f || v < -1e-4f || u + v > 1.0f + 1e-4f) continue;
                const float y = t.a.y + u * (t.b.y - t.a.y) + v * (t.c.y - t.a.y);
                if (y <= ceilY && y > bestY) {
                    bestY = y;
                    bestN = t.normal;
                    hit = true;
                }
            }
        } else {
            if (nd.left >= 0) stack[sp++] = nd.left;
            if (nd.right >= 0) stack[sp++] = nd.right;
        }
    }
    if (hit) {
        outY = bestY;
        if (outNormal) *outNormal = bestN;
    }
    return hit;
}

Vec3 MeshCollisionBvh::resolveCapsule(Vec3 feetPos, float radius, float height) const {
    if (nodes_.empty()) return feetPos;
    Vec3 p = feetPos;
    const float yMin = p.y + 0.32f;
    const float yMax = p.y + std::max(0.5f, height - 0.1f);
    for (int iter = 0; iter < 4; ++iter) {
        bool moved = false;
        int stack[64];
        int sp = 0;
        stack[sp++] = 0;
        while (sp > 0) {
            const CollisionNode& nd = nodes_[size_t(stack[--sp])];
            if (p.x + radius < nd.bmin.x || p.x - radius > nd.bmax.x) continue;
            if (p.z + radius < nd.bmin.z || p.z - radius > nd.bmax.z) continue;
            if (yMax < nd.bmin.y || yMin > nd.bmax.y) continue;
            if (nd.count > 0) {
                for (int k = 0; k < nd.count; ++k) {
                    const CollisionTri& t = tris_[size_t(indices_[size_t(nd.first + k)])];
                    if ((t.flags & COL_SOLID) == 0 || t.normal.y >= 0.55f) continue;
                    if (p.x + radius < t.bmin.x || p.x - radius > t.bmax.x) continue;
                    if (p.z + radius < t.bmin.z || p.z - radius > t.bmax.z) continue;
                    if (yMax < t.bmin.y || yMin > t.bmax.y) continue;
                    const float segY = std::clamp((t.bmin.y + t.bmax.y) * 0.5f, yMin, yMax);
                    const Vec3 q{p.x, segY, p.z};
                    const Vec3 cp = closestPointOnTri(q, t.a, t.b, t.c);
                    const float dx = q.x - cp.x;
                    const float dz = q.z - cp.z;
                    const float dy = q.y - cp.y;
                    if (std::abs(dy) > radius + 0.25f) continue;
                    const float d2 = dx * dx + dz * dz;
                    if (d2 >= radius * radius || d2 < 1e-9f) continue;
                    const float d = std::sqrt(d2);
                    const float push = radius - d;
                    p.x += (dx / d) * push;
                    p.z += (dz / d) * push;
                    moved = true;
                }
            } else {
                if (nd.left >= 0) stack[sp++] = nd.left;
                if (nd.right >= 0) stack[sp++] = nd.right;
            }
        }
        if (!moved) break;
    }
    return p;
}

bool MeshCollisionBvh::raycast(Vec3 origin, Vec3 dir, float maxDist, float& outT, Vec3* outNormal) const {
    if (nodes_.empty()) return false;
    const Vec3 invDir{
        std::abs(dir.x) > 1e-8f ? 1.0f / dir.x : 1e8f,
        std::abs(dir.y) > 1e-8f ? 1.0f / dir.y : 1e8f,
        std::abs(dir.z) > 1e-8f ? 1.0f / dir.z : 1e8f,
    };
    float bestT = maxDist;
    Vec3 bestN{0, 1, 0};
    bool hit = false;

    int stack[64];
    int sp = 0;
    stack[sp++] = 0;
    while (sp > 0) {
        const CollisionNode& nd = nodes_[size_t(stack[--sp])];
        if (!rayBox(origin, invDir, nd.bmin, nd.bmax, bestT)) continue;
        if (nd.count > 0) {
            for (int k = 0; k < nd.count; ++k) {
                const CollisionTri& t = tris_[size_t(indices_[size_t(nd.first + k)])];
                if ((t.flags & COL_SOLID) == 0) continue;
                float tt = 0.0f;
                if (rayTriangle(origin, dir, t.a, t.b, t.c, tt) && tt < bestT) {
                    bestT = tt;
                    bestN = t.normal;
                    hit = true;
                }
            }
        } else {
            if (nd.left >= 0) stack[sp++] = nd.left;
            if (nd.right >= 0) stack[sp++] = nd.right;
        }
    }
    if (hit) {
        outT = bestT;
        if (outNormal) *outNormal = bestN;
    }
    return hit;
}

}
