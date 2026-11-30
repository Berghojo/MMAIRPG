#include "engine/world/navmesh.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <queue>
#include <unordered_map>

namespace mm {

namespace {

constexpr uint32_t NAV_MAGIC = 0x564E4D4Du;
constexpr uint32_t NAV_VERSION = 1;

struct QuantVert {
    int32_t x, y, z;
    bool operator==(const QuantVert& o) const { return x == o.x && y == o.y && z == o.z; }
};

struct QuantVertHash {
    size_t operator()(const QuantVert& v) const {
        uint64_t h = uint64_t(uint32_t(v.x)) * 73856093ull ^ uint64_t(uint32_t(v.y)) * 19349663ull ^
                     uint64_t(uint32_t(v.z)) * 83492791ull;
        return size_t(h);
    }
};

struct EdgeKey {
    int a, b;
    bool operator==(const EdgeKey& o) const { return a == o.a && b == o.b; }
};

struct EdgeKeyHash {
    size_t operator()(const EdgeKey& e) const {
        return size_t(uint64_t(uint32_t(e.a)) * 2654435761ull ^ uint64_t(uint32_t(e.b)));
    }
};

float triArea2D(Vec2 a, Vec2 b, Vec2 c) {
    return (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
}

bool pointInTriXZ(Vec3 p, const Vec3 v[3]) {
    const Vec2 p2{p.x, p.z}, a{v[0].x, v[0].z}, b{v[1].x, v[1].z}, c{v[2].x, v[2].z};
    const float c0 = triArea2D(a, b, p2);
    const float c1 = triArea2D(b, c, p2);
    const float c2 = triArea2D(c, a, p2);
    return (c0 >= -1e-3f && c1 >= -1e-3f && c2 >= -1e-3f) || (c0 <= 1e-3f && c1 <= 1e-3f && c2 <= 1e-3f);
}

Vec2 xz(Vec3 v) { return {v.x, v.z}; }

}  // namespace

void NavMesh::clear() {
    polys_.clear();
    gridStart_.clear();
    gridPolys_.clear();
    gw_ = gh_ = 0;
}

bool NavMesh::buildFromCollision(const MeshCollisionBvh& col, float maxSlopeCos, float cell) {
    clear();
    if (col.empty()) return false;
    cell_ = std::max(1.5f, cell * 2.0f);

    std::unordered_map<QuantVert, int, QuantVertHash> vMap;
    struct EdgeRef {
        int poly, edge;
    };
    std::unordered_map<EdgeKey, std::vector<EdgeRef>, EdgeKeyHash> edgeMap;

    auto vertId = [&](Vec3 p) {
        const QuantVert q{int32_t(std::lround(p.x * 20.0f)), int32_t(std::lround(p.y * 20.0f)), int32_t(std::lround(p.z * 20.0f))};
        auto [it, ins] = vMap.emplace(q, int(vMap.size()));
        return it->second;
    };

    for (const CollisionTri& t : col.triangles()) {
        if ((t.flags & COL_WALKABLE) == 0 || t.normal.y < maxSlopeCos) continue;
        NavPoly np;
        np.verts[0] = t.a;
        np.verts[1] = t.b;
        np.verts[2] = t.c;
        np.center = (t.a + t.b + t.c) / 3.0f;
        const int pIdx = int(polys_.size());
        polys_.push_back(np);

        const int ids[3] = {vertId(t.a), vertId(t.b), vertId(t.c)};
        for (int e = 0; e < 3; ++e) {
            const int u = ids[e], v = ids[(e + 1) % 3];
            const EdgeKey key{std::min(u, v), std::max(u, v)};
            edgeMap[key].push_back({pIdx, e});
        }
    }
    if (polys_.empty()) return false;

    for (auto& [key, refs] : edgeMap) {
        if (refs.size() < 2) continue;
        for (size_t i = 0; i + 1 < refs.size(); i += 2) {
            const EdgeRef r0 = refs[i], r1 = refs[i + 1];
            if (r0.poly == r1.poly) continue;
            const Vec3 pA = polys_[size_t(r0.poly)].verts[r0.edge];
            const Vec3 pB = polys_[size_t(r0.poly)].verts[(r0.edge + 1) % 3];
            const float w = length(pB - pA);
            polys_[size_t(r0.poly)].neighbors[r0.edge] = r1.poly;
            polys_[size_t(r0.poly)].edgeWidth[r0.edge] = w;
            polys_[size_t(r1.poly)].neighbors[r1.edge] = r0.poly;
            polys_[size_t(r1.poly)].edgeWidth[r1.edge] = w;
        }
    }

    buildSpatialGrid();
    return true;
}

void NavMesh::buildSpatialGrid() {
    if (polys_.empty()) return;
    float mnX = std::numeric_limits<float>::max(), mxX = -std::numeric_limits<float>::max();
    float mnZ = std::numeric_limits<float>::max(), mxZ = -std::numeric_limits<float>::max();
    for (const NavPoly& p : polys_) {
        mnX = std::min(mnX, p.center.x);
        mxX = std::max(mxX, p.center.x);
        mnZ = std::min(mnZ, p.center.z);
        mxZ = std::max(mxZ, p.center.z);
    }
    x0_ = mnX - cell_;
    z0_ = mnZ - cell_;
    gw_ = std::max(1, int((mxX - x0_) / cell_) + 2);
    gh_ = std::max(1, int((mxZ - z0_) / cell_) + 2);
    const int nCells = gw_ * gh_;
    std::vector<int> counts(size_t(nCells), 0);
    auto cellOf = [&](Vec3 c) {
        const int cx = std::clamp(int((c.x - x0_) / cell_), 0, gw_ - 1);
        const int cz = std::clamp(int((c.z - z0_) / cell_), 0, gh_ - 1);
        return cz * gw_ + cx;
    };
    for (const NavPoly& p : polys_) counts[size_t(cellOf(p.center))]++;
    gridStart_.assign(size_t(nCells) + 1, 0);
    for (int i = 0; i < nCells; ++i) gridStart_[size_t(i + 1)] = gridStart_[size_t(i)] + counts[size_t(i)];
    gridPolys_.resize(polys_.size());
    std::vector<int> cursor = gridStart_;
    for (int i = 0; i < int(polys_.size()); ++i) {
        const int c = cellOf(polys_[size_t(i)].center);
        gridPolys_[size_t(cursor[size_t(c)]++)] = i;
    }
}

int NavMesh::nearestPoly(Vec3 p) const {
    if (polys_.empty() || gw_ <= 0) return -1;
    const int cx0 = std::clamp(int((p.x - x0_) / cell_), 0, gw_ - 1);
    const int cz0 = std::clamp(int((p.z - z0_) / cell_), 0, gh_ - 1);
    int best = -1;
    float bestD2 = std::numeric_limits<float>::max();

    for (int rad = 0; rad <= 4 && best < 0; ++rad) {
        const int xLo = std::max(0, cx0 - rad), xHi = std::min(gw_ - 1, cx0 + rad);
        const int zLo = std::max(0, cz0 - rad), zHi = std::min(gh_ - 1, cz0 + rad);
        for (int cz = zLo; cz <= zHi; ++cz) {
            for (int cx = xLo; cx <= xHi; ++cx) {
                const int c = cz * gw_ + cx;
                for (int k = gridStart_[size_t(c)]; k < gridStart_[size_t(c) + 1]; ++k) {
                    const int pi = gridPolys_[size_t(k)];
                    const NavPoly& np = polys_[size_t(pi)];
                    const float dy = np.center.y - p.y;
                    if (std::abs(dy) > 6.0f) continue;
                    const float d2 = dot(np.center - p, np.center - p);
                    if (pointInTriXZ(p, np.verts) && d2 * 0.25f < bestD2) {
                        bestD2 = d2 * 0.25f;
                        best = pi;
                    } else if (d2 < bestD2) {
                        bestD2 = d2;
                        best = pi;
                    }
                }
            }
        }
    }
    if (best >= 0) return best;
    for (int i = 0; i < int(polys_.size()); ++i) {
        const float d2 = dot(polys_[size_t(i)].center - p, polys_[size_t(i)].center - p);
        if (d2 < bestD2) {
            bestD2 = d2;
            best = i;
        }
    }
    return best;
}

bool NavMesh::findPath(Vec3 start, Vec3 goal, float radius, std::vector<Vec3>& out) const {
    out.clear();
    const int sPoly = nearestPoly(start);
    const int gPoly = nearestPoly(goal);
    if (sPoly < 0 || gPoly < 0) return false;
    if (sPoly == gPoly) {
        out.push_back(start);
        out.push_back(goal);
        return true;
    }

    const int n = int(polys_.size());
    std::vector<float> gScore(size_t(n), std::numeric_limits<float>::max());
    std::vector<int> parent(size_t(n), -1);
    std::vector<uint8_t> closed(size_t(n), 0);

    struct Node {
        float f;
        int idx;
        bool operator>(const Node& o) const { return f > o.f; }
    };
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> pq;
    gScore[size_t(sPoly)] = 0.0f;
    pq.push({length(polys_[size_t(sPoly)].center - goal), sPoly});

    bool found = false;
    while (!pq.empty()) {
        const Node cur = pq.top();
        pq.pop();
        if (closed[size_t(cur.idx)]) continue;
        closed[size_t(cur.idx)] = 1;
        if (cur.idx == gPoly) {
            found = true;
            break;
        }
        const NavPoly& np = polys_[size_t(cur.idx)];
        for (int e = 0; e < 3; ++e) {
            const int nb = np.neighbors[e];
            if (nb < 0 || closed[size_t(nb)]) continue;
            if (np.edgeWidth[e] < radius * 1.4f) continue;
            const float step = length(polys_[size_t(nb)].center - np.center);
            const float ng = gScore[size_t(cur.idx)] + step;
            if (ng < gScore[size_t(nb)]) {
                gScore[size_t(nb)] = ng;
                parent[size_t(nb)] = cur.idx;
                pq.push({ng + length(polys_[size_t(nb)].center - goal), nb});
            }
        }
    }
    if (!found) return false;

    std::vector<int> polyChain;
    for (int cur = gPoly; cur != -1; cur = parent[size_t(cur)]) polyChain.push_back(cur);
    std::reverse(polyChain.begin(), polyChain.end());

    struct Portal {
        Vec3 left, right;
    };
    std::vector<Portal> portals;
    portals.push_back({start, start});
    for (size_t i = 0; i + 1 < polyChain.size(); ++i) {
        const NavPoly& a = polys_[size_t(polyChain[i])];
        const int b = polyChain[i + 1];
        for (int e = 0; e < 3; ++e) {
            if (a.neighbors[e] == b) {
                const Vec3 v0 = a.verts[e];
                const Vec3 v1 = a.verts[(e + 1) % 3];
                portals.push_back({v0, v1});
                break;
            }
        }
    }
    portals.push_back({goal, goal});

    out.push_back(start);
    Vec3 portalApex = portals[0].left;
    Vec3 portalLeft = portals[0].left;
    Vec3 portalRight = portals[0].right;
    int apexIdx = 0, leftIdx = 0, rightIdx = 0;
    for (int i = 1; i < int(portals.size()); ++i) {
        const Vec3 left = portals[size_t(i)].left;
        const Vec3 right = portals[size_t(i)].right;

        if (triArea2D(xz(portalApex), xz(portalRight), xz(right)) <= 0.0f) {
            if (length(xz(portalApex) - xz(portalRight)) < 1e-4f || triArea2D(xz(portalApex), xz(portalLeft), xz(right)) > 0.0f) {
                portalRight = right;
                rightIdx = i;
            } else {
                out.push_back(portalLeft);
                portalApex = portalLeft;
                apexIdx = leftIdx;
                portalLeft = portalApex;
                portalRight = portalApex;
                leftIdx = apexIdx;
                rightIdx = apexIdx;
                i = apexIdx;
                continue;
            }
        }

        if (triArea2D(xz(portalApex), xz(portalLeft), xz(left)) >= 0.0f) {
            if (length(xz(portalApex) - xz(portalLeft)) < 1e-4f || triArea2D(xz(portalApex), xz(portalRight), xz(left)) < 0.0f) {
                portalLeft = left;
                leftIdx = i;
            } else {
                out.push_back(portalRight);
                portalApex = portalRight;
                apexIdx = rightIdx;
                portalLeft = portalApex;
                portalRight = portalApex;
                leftIdx = apexIdx;
                rightIdx = apexIdx;
                i = apexIdx;
                continue;
            }
        }
    }
    out.push_back(goal);
    return true;
}

bool NavMesh::saveBinary(const std::string& path) const {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    const uint32_t count = uint32_t(polys_.size());
    f.write(reinterpret_cast<const char*>(&NAV_MAGIC), sizeof(NAV_MAGIC));
    f.write(reinterpret_cast<const char*>(&NAV_VERSION), sizeof(NAV_VERSION));
    f.write(reinterpret_cast<const char*>(&cell_), sizeof(cell_));
    f.write(reinterpret_cast<const char*>(&count), sizeof(count));
    if (count > 0) f.write(reinterpret_cast<const char*>(polys_.data()), std::streamsize(count * sizeof(NavPoly)));
    return f.good();
}

bool NavMesh::loadBinary(const std::string& path) {
    clear();
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    uint32_t magic = 0, version = 0, count = 0;
    float cell = 6.0f;
    f.read(reinterpret_cast<char*>(&magic), sizeof(magic));
    f.read(reinterpret_cast<char*>(&version), sizeof(version));
    f.read(reinterpret_cast<char*>(&cell), sizeof(cell));
    f.read(reinterpret_cast<char*>(&count), sizeof(count));
    if (!f || magic != NAV_MAGIC || version != NAV_VERSION || count > 2000000u) return false;
    cell_ = std::max(1.5f, cell);
    polys_.resize(count);
    if (count > 0) f.read(reinterpret_cast<char*>(polys_.data()), std::streamsize(count * sizeof(NavPoly)));
    if (!f) {
        clear();
        return false;
    }
    buildSpatialGrid();
    return true;
}

}
