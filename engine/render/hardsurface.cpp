#include "engine/render/hardsurface.hpp"

#include "engine/render/simplify.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <unordered_map>

namespace mm::hs {

namespace {

float cross2(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }

bool segmentsCross(Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    const float d1 = cross2(b - a, c - a), d2 = cross2(b - a, d - a), d3 = cross2(d - c, a - c), d4 = cross2(d - c, b - c);
    return ((d1 > 1e-12f && d2 < -1e-12f) || (d1 < -1e-12f && d2 > 1e-12f)) && ((d3 > 1e-12f && d4 < -1e-12f) || (d3 < -1e-12f && d4 > 1e-12f));
}

bool inTriangle(Vec2 p, Vec2 a, Vec2 b, Vec2 c) {
    const float e = -1e-9f;
    return cross2(b - a, p - a) > e && cross2(c - b, p - b) > e && cross2(a - c, p - c) > e;
}

/** Left-hand miter offset of a closed loop (inside of a CCW outline / outside of a CW hole), limited miter. */
std::vector<Vec2> insetLoop(const std::vector<Vec2>& loop, const std::vector<float>& amount) {
    const size_t n = loop.size();
    std::vector<Vec2> out(n);
    for (size_t i = 0; i < n; ++i) {
        const Vec2 a = loop[(i + n - 1) % n], b = loop[i], c = loop[(i + 1) % n];
        const Vec2 e0 = normalize(b - a), e1 = normalize(c - b);
        const Vec2 n0{-e0.y, e0.x}, n1{-e1.y, e1.x};
        Vec2 m = normalize(n0 + n1);
        const float cosHalf = std::max(dot(m, n1), 0.35f);  // miter limit ~ 2.9x
        if (length(n0 + n1) < 1e-6f) m = n1;
        out[i] = b + m * (amount[i] / cosHalf);
    }
    return out;
}

}  // namespace

// ------------------------------------------------------------------------------------------------ Soup

void Soup::quadFacing(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 want) {
    const Vec3 n = cross(c - a, d - b);
    if (dot(n, want) >= 0) quad(add(a), add(b), add(c), add(d));
    else quad(add(d), add(c), add(b), add(a));
}

void Soup::append(const Soup& o, const Mat4& xf) {
    const uint32_t base = uint32_t(p.size());
    for (const Vec3& v : o.p) p.push_back(xf.transformPoint(v));
    // a mirroring transform (negative determinant) flips the winding
    const Vec3 x = xf.transformDir({1, 0, 0}), y = xf.transformDir({0, 1, 0}), z = xf.transformDir({0, 0, 1});
    const bool mirror = dot(cross(x, y), z) < 0;
    for (size_t i = 0; i + 2 < o.idx.size(); i += 3) {
        if (mirror) tri(base + o.idx[i], base + o.idx[i + 2], base + o.idx[i + 1]);
        else tri(base + o.idx[i], base + o.idx[i + 1], base + o.idx[i + 2]);
    }
}

void Soup::flip() {
    for (size_t i = 0; i + 2 < idx.size(); i += 3) std::swap(idx[i + 1], idx[i + 2]);
}

void Soup::bounds(Vec3& lo, Vec3& hi) const {
    lo = {1e30f, 1e30f, 1e30f};
    hi = {-1e30f, -1e30f, -1e30f};
    for (const Vec3& v : p) {
        lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
        hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
    }
}

size_t simplify(Soup& s, float maxError) {
    std::map<std::tuple<int64_t, int64_t, int64_t>, uint32_t> weld;
    std::vector<Vec3> pos;
    std::vector<uint32_t> idx;
    idx.reserve(s.idx.size());
    for (uint32_t i : s.idx) {
        const Vec3 v = s.p[i];
        const auto q = [](float x) { return int64_t(std::llround(double(x) * 1e5)); };
        const auto key = std::make_tuple(q(v.x), q(v.y), q(v.z));
        auto it = weld.find(key);
        if (it == weld.end()) {
            it = weld.emplace(key, uint32_t(pos.size())).first;
            pos.push_back(v);
        }
        idx.push_back(it->second);
    }
    // drop triangles that collapsed in the weld (the simplifier expects proper triangles)
    std::vector<uint32_t> clean;
    for (size_t t = 0; t + 2 < idx.size(); t += 3)
        if (idx[t] != idx[t + 1] && idx[t + 1] != idx[t + 2] && idx[t] != idx[t + 2]) clean.insert(clean.end(), {idx[t], idx[t + 1], idx[t + 2]});
    simplifyMesh(pos, clean, maxError);
    s.p = std::move(pos);
    s.idx = std::move(clean);
    return s.triangles();
}

size_t dropSmall(Soup& s, float minDiag) {
    // union-find over welded positions
    std::map<std::tuple<int64_t, int64_t, int64_t>, uint32_t> weld;
    std::vector<uint32_t> wid(s.p.size());
    for (size_t i = 0; i < s.p.size(); ++i) {
        const auto q = [](float x) { return int64_t(std::llround(double(x) * 1e5)); };
        const auto key = std::make_tuple(q(s.p[i].x), q(s.p[i].y), q(s.p[i].z));
        wid[i] = weld.emplace(key, uint32_t(weld.size())).first->second;
    }
    std::vector<uint32_t> parent(weld.size());
    for (size_t i = 0; i < parent.size(); ++i) parent[i] = uint32_t(i);
    auto find = [&](uint32_t x) {
        while (parent[x] != x) x = parent[x] = parent[parent[x]];
        return x;
    };
    for (size_t t = 0; t + 2 < s.idx.size(); t += 3) {
        const uint32_t a = find(wid[s.idx[t]]), b = find(wid[s.idx[t + 1]]), c = find(wid[s.idx[t + 2]]);
        parent[b] = a;
        parent[find(c)] = a;
    }
    std::vector<Vec3> lo(parent.size(), Vec3{1e30f, 1e30f, 1e30f}), hi(parent.size(), Vec3{-1e30f, -1e30f, -1e30f});
    for (size_t i = 0; i < s.p.size(); ++i) {
        const uint32_t r = find(wid[i]);
        const Vec3 v = s.p[i];
        lo[r] = {std::min(lo[r].x, v.x), std::min(lo[r].y, v.y), std::min(lo[r].z, v.z)};
        hi[r] = {std::max(hi[r].x, v.x), std::max(hi[r].y, v.y), std::max(hi[r].z, v.z)};
    }
    std::vector<uint32_t> keep;
    for (size_t t = 0; t + 2 < s.idx.size(); t += 3) {
        const uint32_t r = find(wid[s.idx[t]]);
        if (length(hi[r] - lo[r]) >= minDiag) keep.insert(keep.end(), {s.idx[t], s.idx[t + 1], s.idx[t + 2]});
    }
    s.idx = std::move(keep);
    return s.triangles();
}

MeshData stripMesh(const Soup& s) {
    std::vector<Vec3> normals(s.p.size(), Vec3{0, 0, 0});
    for (size_t t = 0; t + 2 < s.idx.size(); t += 3) {
        const uint32_t a = s.idx[t], b = s.idx[t + 1], c = s.idx[t + 2];
        const Vec3 areaNormal = cross(s.p[b] - s.p[a], s.p[c] - s.p[a]);
        for (uint32_t corner : {a, b, c}) normals[corner] += areaNormal;
    }
    MeshData mesh;
    for (size_t i = 0; i < s.p.size(); ++i) {
        const float size = length(normals[i]);
        const Vec3 normal = size > 1e-12f ? normals[i] * (1.0f / size) : Vec3{0, 1, 0};
        mesh.vertex(s.p[i], normal, s.uv[i].x, s.uv[i].y);
    }
    mesh.indices = s.idx;
    return mesh;
}

MeshData toMesh(const Soup& s, float creaseDeg) {
    MeshData m;
    const size_t nt = s.idx.size() / 3;
    // weld positions on a 10 micrometre grid
    std::map<std::tuple<int64_t, int64_t, int64_t>, uint32_t> weld;
    std::vector<uint32_t> wid(s.p.size());
    for (size_t i = 0; i < s.p.size(); ++i) {
        const auto q = [](float v) { return int64_t(std::llround(double(v) * 1e5)); };
        const auto key = std::make_tuple(q(s.p[i].x), q(s.p[i].y), q(s.p[i].z));
        const auto it = weld.find(key);
        if (it != weld.end()) wid[i] = it->second;
        else wid[i] = weld[key] = uint32_t(weld.size());
    }
    std::vector<Vec3> fn(nt);
    std::vector<std::vector<uint32_t>> around(weld.size());
    std::vector<Vec3> neighborSum(weld.size(), Vec3{0, 0, 0});
    std::vector<float> neighborEdgeLen(weld.size(), 0.0f);
    std::vector<uint32_t> neighborCount(weld.size(), 0);
    std::vector<std::vector<uint32_t>> adj(weld.size());
    for (size_t t = 0; t < nt; ++t) {
        const uint32_t i0 = s.idx[t * 3], i1 = s.idx[t * 3 + 1], i2 = s.idx[t * 3 + 2];
        const Vec3 a = s.p[i0], b = s.p[i1], c = s.p[i2];
        fn[t] = cross(b - a, c - a);
        const uint32_t wTri[3] = {wid[i0], wid[i1], wid[i2]};
        const Vec3 pTri[3] = {a, b, c};
        for (int k = 0; k < 3; ++k) {
            around[wTri[k]].push_back(uint32_t(t));
            const uint32_t u = wTri[k], w = wTri[(k + 1) % 3];
            const Vec3 d = pTri[(k + 1) % 3] - pTri[k];
            const float el = length(d);
            neighborSum[u] += d, neighborEdgeLen[u] += el, ++neighborCount[u];
            neighborSum[w] -= d, neighborEdgeLen[w] += el, ++neighborCount[w];
            if (u != w) {
                adj[u].push_back(w);
                adj[w].push_back(u);
            }
        }
    }
    std::vector<Vec3> wpos(weld.size());
    for (size_t i = 0; i < s.p.size(); ++i) wpos[wid[i]] = s.p[i];
    constexpr float PROX_R = 0.022f;
    constexpr float PROX_R2 = PROX_R * PROX_R;
    constexpr float PROX_MIN2 = 0.0055f * 0.0055f;
    auto cellKey = [](int x, int y, int z) -> uint64_t {
        return (uint64_t(uint32_t(x + 1048576)) << 42) | (uint64_t(uint32_t(y + 1048576)) << 21) | uint64_t(uint32_t(z + 1048576));
    };
    auto cellOf = [](float v) { return int(std::floor(v / PROX_R)); };
    std::unordered_map<uint64_t, std::vector<uint32_t>> grid;
    grid.reserve(weld.size());
    for (uint32_t wi = 0; wi < uint32_t(weld.size()); ++wi) grid[cellKey(cellOf(wpos[wi].x), cellOf(wpos[wi].y), cellOf(wpos[wi].z))].push_back(wi);
    const float cosCrease = std::cos(creaseDeg * PI / 180.0f);
    std::map<std::tuple<uint32_t, int, int, int>, uint32_t> out;
    m.indices.reserve(s.idx.size());
    for (size_t t = 0; t < nt; ++t) {
        if (length(fn[t]) < 1e-14f) continue;
        const Vec3 nf = normalize(fn[t]);
        for (int k = 0; k < 3; ++k) {
            const uint32_t pi = s.idx[t * 3 + size_t(k)], w = wid[pi];
            Vec3 n{0, 0, 0};
            for (uint32_t g : around[w])
                if (length(fn[g]) > 1e-14f && dot(normalize(fn[g]), nf) >= cosCrease) n += fn[g];
            n = length(n) > 1e-14f ? normalize(n) : nf;
            const auto q = [](float v) { return int(std::lround(v * 511.0f)); };
            const auto key = std::make_tuple(w, q(n.x), q(n.y), q(n.z));
            const auto it = out.find(key);
            uint32_t v;
            if (it != out.end()) {
                v = it->second;
            } else {
                float cavity = 0.0f;
                float convex = 0.0f;
                if (neighborCount[w] > 0 && neighborEdgeLen[w] > 1e-6f) {
                    const float meanEdge = neighborEdgeLen[w] / float(neighborCount[w]);
                    const Vec3 meanDelta = neighborSum[w] / float(neighborCount[w]);
                    const float signedCurv = dot(meanDelta, n) / std::max(meanEdge, 1e-4f);
                    cavity = std::clamp(signedCurv * 1.55f, 0.0f, 1.0f);
                    convex = std::clamp(-signedCurv * 1.75f, 0.0f, 1.0f);
                }
                const Vec3 p = s.p[pi];
                const int cx = cellOf(p.x), cy = cellOf(p.y), cz = cellOf(p.z);
                float prox = 0.0f;
                const auto& nbs = adj[w];
                for (int dz = -1; dz <= 1; ++dz)
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            const auto git = grid.find(cellKey(cx + dx, cy + dy, cz + dz));
                            if (git == grid.end()) continue;
                            for (uint32_t ow : git->second) {
                                if (ow == w) continue;
                                const Vec3 d = wpos[ow] - p;
                                const float d2 = dot(d, d);
                                if (d2 <= PROX_MIN2 || d2 >= PROX_R2) continue;
                                const float dist = std::sqrt(d2);
                                const float up = dot(d, n) / dist;
                                if (up <= 0.34f) continue;
                                if (std::find(nbs.begin(), nbs.end(), ow) != nbs.end()) continue;
                                const float falloff = 1.0f - dist / PROX_R;
                                const float wProx = falloff * falloff * (3.0f - 2.0f * falloff) * std::clamp((up - 0.34f) / 0.56f, 0.0f, 1.0f);
                                prox = std::max(prox, wProx);
                            }
                        }
                const float occ = std::clamp(0.54f * cavity + 0.42f * prox, 0.0f, 0.76f);
                const float ao = std::clamp(1.0f - occ, 0.24f, 1.0f);
                v = out[key] = m.vertex(p, n, 0, 0, 0, 0, convex, ao);
            }
            m.indices.push_back(v);
        }
    }
    return m;
}

// ------------------------------------------------------------------------------------------------ triangulation

float polygonArea(const std::vector<Vec2>& poly) {
    float a = 0;
    for (size_t i = 0; i < poly.size(); ++i) a += cross2(poly[i], poly[(i + 1) % poly.size()]);
    return a * 0.5f;
}

std::vector<uint32_t> triangulate(const std::vector<Vec2>& outerIn, const std::vector<std::vector<Vec2>>& holesIn) {
    // global indices: outer, then each hole in order
    std::vector<Vec2> pts(outerIn);
    std::vector<uint32_t> poly(outerIn.size());
    for (size_t i = 0; i < poly.size(); ++i) poly[i] = uint32_t(i);
    if (polygonArea(outerIn) < 0) std::reverse(poly.begin(), poly.end());
    struct Hole {
        std::vector<uint32_t> ids;
        float maxX;
    };
    std::vector<Hole> holes;
    for (const auto& h : holesIn) {
        Hole hh{{}, -1e30f};
        const uint32_t base = uint32_t(pts.size());
        for (size_t i = 0; i < h.size(); ++i) {
            pts.push_back(h[i]);
            hh.ids.push_back(base + uint32_t(i));
            hh.maxX = std::max(hh.maxX, h[i].x);
        }
        if (polygonArea(h) > 0) std::reverse(hh.ids.begin(), hh.ids.end());  // holes clockwise
        holes.push_back(std::move(hh));
    }
    std::sort(holes.begin(), holes.end(), [](const Hole& a, const Hole& b) { return a.maxX > b.maxX; });
    // bridge each hole (rightmost first) to the nearest polygon vertex it can see
    for (size_t hi = 0; hi < holes.size(); ++hi) {
        const Hole& h = holes[hi];
        size_t mi = 0;
        for (size_t i = 1; i < h.ids.size(); ++i)
            if (pts[h.ids[i]].x > pts[h.ids[mi]].x) mi = i;
        const Vec2 M = pts[h.ids[mi]];
        size_t best = 0;
        float bestD = 1e30f;
        for (size_t i = 0; i < poly.size(); ++i) {
            const Vec2 V = pts[poly[i]];
            const float d = dot(V - M, V - M);
            if (d >= bestD) continue;
            bool blocked = false;
            auto test = [&](const std::vector<uint32_t>& loop) {
                for (size_t k = 0; k < loop.size() && !blocked; ++k)
                    blocked = segmentsCross(M, V, pts[loop[k]], pts[loop[(k + 1) % loop.size()]]);
            };
            test(poly);
            for (size_t o = hi; o < holes.size() && !blocked; ++o) test(holes[o].ids);
            if (!blocked) {
                bestD = d;
                best = i;
            }
        }
        std::vector<uint32_t> merged(poly.begin(), poly.begin() + std::ptrdiff_t(best) + 1);
        for (size_t k = 0; k <= h.ids.size(); ++k) merged.push_back(h.ids[(mi + k) % h.ids.size()]);
        merged.insert(merged.end(), poly.begin() + std::ptrdiff_t(best), poly.end());
        poly = std::move(merged);
    }
    // ear clipping
    std::vector<uint32_t> tris;
    std::vector<uint32_t> v = poly;
    size_t guard = 0;
    while (v.size() > 3 && guard < 100000) {
        ++guard;
        bool clipped = false;
        const size_t n = v.size();
        for (size_t i = 0; i < n; ++i) {
            const uint32_t ia = v[(i + n - 1) % n], ib = v[i], ic = v[(i + 1) % n];
            const Vec2 a = pts[ia], b = pts[ib], c = pts[ic];
            if (cross2(b - a, c - b) <= 1e-12f) continue;  // reflex or flat
            bool ear = true;
            for (size_t k = 0; k < n && ear; ++k) {
                const uint32_t ik = v[k];
                if (ik == ia || ik == ib || ik == ic) continue;
                const Vec2 q = pts[ik];
                if ((q.x == a.x && q.y == a.y) || (q.x == b.x && q.y == b.y) || (q.x == c.x && q.y == c.y)) continue;  // bridge copies
                ear = !inTriangle(q, a, b, c);
            }
            if (!ear) continue;
            tris.insert(tris.end(), {ia, ib, ic});
            v.erase(v.begin() + std::ptrdiff_t(i));
            clipped = true;
            break;
        }
        if (!clipped) {  // numerically stuck (collinear runs): drop the flattest vertex
            size_t worst = 0;
            float wa = 1e30f;
            for (size_t i = 0; i < n; ++i) {
                const float ar = std::abs(cross2(pts[v[i]] - pts[v[(i + n - 1) % n]], pts[v[(i + 1) % n]] - pts[v[i]]));
                if (ar < wa) wa = ar, worst = i;
            }
            v.erase(v.begin() + std::ptrdiff_t(worst));
        }
    }
    if (v.size() == 3 && cross2(pts[v[1]] - pts[v[0]], pts[v[2]] - pts[v[1]]) > 0) tris.insert(tris.end(), {v[0], v[1], v[2]});
    return tris;
}

// ------------------------------------------------------------------------------------------------ generators

Soup extrude(const std::vector<Vec2>& outer, const std::vector<std::vector<Vec2>>& holes, const std::vector<float>& halfIn, float bevel) {
    Soup s;
    // loops in the orientation the walls need: outer CCW, holes CW (material always on the left)
    std::vector<std::vector<Vec2>> loops{outer};
    std::vector<std::vector<float>> halves;
    auto halfAt = [&](size_t g) { return halfIn.size() == 1 ? halfIn[0] : halfIn[std::min(g, halfIn.size() - 1)]; };
    size_t g = 0;
    for (size_t li = 0; li <= holes.size(); ++li) {
        const std::vector<Vec2>& src = li == 0 ? outer : holes[li - 1];
        std::vector<float> h(src.size());
        for (size_t i = 0; i < src.size(); ++i) h[i] = halfAt(g++);
        std::vector<Vec2> loop = src;
        const bool flip = li == 0 ? polygonArea(src) < 0 : polygonArea(src) > 0;
        if (flip) {
            std::reverse(loop.begin(), loop.end());
            std::reverse(h.begin(), h.end());
        }
        if (li == 0) loops[0] = loop;
        else loops.push_back(loop);
        halves.push_back(h);
    }
    // per vertex chamfer (never more than 80 % of the half thickness)
    std::vector<std::vector<float>> bev(loops.size()), inset(loops.size());
    std::vector<std::vector<Vec2>> inner(loops.size());
    for (size_t li = 0; li < loops.size(); ++li) {
        bev[li].resize(loops[li].size());
        for (size_t i = 0; i < loops[li].size(); ++i) bev[li][i] = std::min(bevel, halves[li][i] * 0.8f);
        inner[li] = bevel > 0 ? insetLoop(loops[li], bev[li]) : loops[li];
    }
    // caps: triangulate the inset loops (same topology as the outline)
    std::vector<Vec2> capOuter = inner[0];
    std::vector<std::vector<Vec2>> capHoles(inner.begin() + 1, inner.end());
    const std::vector<uint32_t> tris = triangulate(capOuter, capHoles);
    std::vector<Vec2> flat;
    std::vector<float> flatH;
    for (size_t li = 0; li < loops.size(); ++li) {
        flat.insert(flat.end(), inner[li].begin(), inner[li].end());
        flatH.insert(flatH.end(), halves[li].begin(), halves[li].end());
    }
    // triangulate() takes holes in any orientation and returns ids into the concatenation in our order
    const uint32_t topBase = uint32_t(s.p.size());
    for (size_t i = 0; i < flat.size(); ++i) s.add({flat[i].x, flat[i].y, flatH[i]});
    const uint32_t botBase = uint32_t(s.p.size());
    for (size_t i = 0; i < flat.size(); ++i) s.add({flat[i].x, flat[i].y, -flatH[i]});
    for (size_t t = 0; t + 2 < tris.size(); t += 3) {
        s.tri(topBase + tris[t], topBase + tris[t + 1], topBase + tris[t + 2]);
        s.tri(botBase + tris[t], botBase + tris[t + 2], botBase + tris[t + 1]);
    }
    // walls: rings top cap -> top chamfer -> bottom chamfer -> bottom cap
    for (size_t li = 0; li < loops.size(); ++li) {
        const size_t n = loops[li].size();
        std::vector<std::vector<Vec3>> rings;
        std::vector<Vec3> rA(n), rB(n), rC(n), rD(n);
        for (size_t i = 0; i < n; ++i) {
            const Vec2 q = loops[li][i], c = inner[li][i];
            const float h = halves[li][i], b = bev[li][i];
            rA[i] = {c.x, c.y, h};
            rB[i] = {q.x, q.y, h - b};
            rC[i] = {q.x, q.y, -h + b};
            rD[i] = {c.x, c.y, -h};
        }
        if (bevel > 0) rings = {rA, rB, rC, rD};
        else rings = {rA, rD};
        for (size_t r = 0; r + 1 < rings.size(); ++r)
            for (size_t i = 0; i < n; ++i) {
                const size_t j = (i + 1) % n;
                s.quad(s.add(rings[r][i]), s.add(rings[r + 1][i]), s.add(rings[r + 1][j]), s.add(rings[r][j]));
            }
    }
    // the walls above run with the material on the left: their winding was derived for that (see tests)
    return s;
}

Soup lathe(const std::vector<Vec2>& profile, int segments, float a0, float a1) {
    Soup s;
    const bool full = std::abs(a1 - a0) >= 6.2831f;
    const int cols = full ? segments : segments + 1;
    std::vector<std::vector<uint32_t>> ring(profile.size());
    for (size_t j = 0; j < profile.size(); ++j) {
        const float r = profile[j].x, y = profile[j].y;
        for (int k = 0; k < cols; ++k) {
            const float a = a0 + (a1 - a0) * float(k) / float(segments);
            ring[j].push_back(s.add({r * std::sin(a), y, r * std::cos(a)}));
            if (r <= 0) break;  // pole: one vertex
        }
    }
    for (size_t j = 0; j + 1 < profile.size(); ++j)
        for (int k = 0; k < segments; ++k) {
            auto at = [&](size_t jj, int kk) { return ring[jj].size() == 1 ? ring[jj][0] : ring[jj][size_t(kk % cols)]; };
            const uint32_t a = at(j, k), b = at(j, k + 1), c = at(j + 1, k + 1), d = at(j + 1, k);
            if (ring[j].size() == 1) s.tri(a, c, d);
            else if (ring[j + 1].size() == 1) s.tri(a, b, c);
            else s.quad(a, b, c, d);
        }
    return s;
}

std::vector<Vec2> circle(float r, int segments) {
    std::vector<Vec2> c;
    for (int i = 0; i < segments; ++i) {
        const float a = 2 * PI * float(i) / float(segments);
        c.push_back({r * std::cos(a), r * std::sin(a)});
    }
    return c;
}

std::vector<Vec2> roundRect(float w, float h, float r, int cs) {
    r = std::min({r, w * 0.5f, h * 0.5f});
    std::vector<Vec2> o;
    const Vec2 cs4[4] = {{w * 0.5f - r, -h * 0.5f + r}, {w * 0.5f - r, h * 0.5f - r}, {-w * 0.5f + r, h * 0.5f - r}, {-w * 0.5f + r, -h * 0.5f + r}};
    for (int q = 0; q < 4; ++q)
        for (int k = 0; k <= cs; ++k) {
            const float a = (float(q) - 1.0f + float(k) / float(std::max(cs, 1))) * PI * 0.5f;
            o.push_back(cs4[q] + Vec2{std::cos(a), std::sin(a)} * r);
            if (r <= 0) break;
        }
    return o;
}

std::vector<Vec2> gearOutline(int teeth, float rRoot, float rTip) {
    std::vector<Vec2> o;
    for (int t = 0; t < teeth; ++t) {
        const float a = 2 * PI * float(t) / float(teeth), step = 2 * PI / float(teeth);
        const float ang[4] = {a, a + step * 0.18f, a + step * 0.45f, a + step * 0.63f};
        const float rad[4] = {rRoot, rTip, rTip, rRoot};
        for (int k = 0; k < 4; ++k) o.push_back({rad[k] * std::cos(ang[k]), rad[k] * std::sin(ang[k])});
    }
    return o;
}

Soup sweep(const std::vector<Vec2>& profile, const std::vector<Vec3>& path, bool closedPath, Vec3 up) {
    Soup s;
    const size_t n = path.size(), m = profile.size();
    if (n < 2 || m < 3) return s;
    std::vector<Vec2> prof = profile;
    if (polygonArea(prof) < 0) std::reverse(prof.begin(), prof.end());
    // parallel-transport frames
    std::vector<Vec3> T(n), N(n);
    for (size_t i = 0; i < n; ++i) {
        const Vec3 a = path[closedPath ? (i + n - 1) % n : (i > 0 ? i - 1 : 0)];
        const Vec3 b = path[closedPath ? (i + 1) % n : std::min(i + 1, n - 1)];
        T[i] = normalize(b - a);
    }
    Vec3 n0 = cross(up, T[0]);
    if (length(n0) < 1e-4f) n0 = cross(Vec3{1, 0, 0}, T[0]);
    N[0] = normalize(n0);
    for (size_t i = 1; i < n; ++i) {  // rotate the previous normal by the rotation taking T[i-1] to T[i] (Rodrigues)
        const Vec3 axis = cross(T[i - 1], T[i]);
        const float sn = length(axis), c = dot(T[i - 1], T[i]);
        Vec3 v = N[i - 1];
        if (sn > 1e-6f) {
            const Vec3 k = axis / sn;
            v = v * c + cross(k, v) * sn + k * (dot(k, v) * (1 - c));
        }
        v = v - T[i] * dot(v, T[i]);
        N[i] = length(v) > 1e-6f ? normalize(v) : N[i - 1];
    }
    std::vector<std::vector<uint32_t>> ring(n);
    for (size_t i = 0; i < n; ++i) {
        const Vec3 B = cross(T[i], N[i]);
        for (const Vec2& q : prof) ring[i].push_back(s.add(path[i] + N[i] * q.x + B * q.y));
    }
    const size_t segs = closedPath ? n : n - 1;
    for (size_t i = 0; i < segs; ++i) {
        const size_t i1 = (i + 1) % n;
        for (size_t k = 0; k < m; ++k) {
            const size_t k1 = (k + 1) % m;
            s.quad(ring[i][k], ring[i][k1], ring[i1][k1], ring[i1][k]);
        }
    }
    if (!closedPath) {
        const std::vector<uint32_t> t = triangulate(prof);
        for (size_t k = 0; k + 2 < t.size(); k += 3) {
            s.tri(ring[n - 1][t[k]], ring[n - 1][t[k + 1]], ring[n - 1][t[k + 2]]);
            s.tri(ring[0][t[k]], ring[0][t[k + 2]], ring[0][t[k + 1]]);
        }
    }
    return s;
}

Soup box(Vec3 c, Vec3 half, float bevel) {
    const std::vector<Vec2> o{{-half.x, -half.y}, {half.x, -half.y}, {half.x, half.y}, {-half.x, half.y}};
    Soup e = extrude(o, half.z, bevel);
    Soup s;
    s.append(e, Mat4::translate(c));
    return s;
}

Soup cylinder(float r, float y0, float y1, int segments, float bevel) {
    const float b = std::min({bevel, r * 0.5f, std::abs(y1 - y0) * 0.4f});
    std::vector<Vec2> prof{{0, y0}};
    if (b > 0) prof.insert(prof.end(), {{r - b, y0}, {r, y0 + b}, {r, y1 - b}, {r - b, y1}});
    else prof.insert(prof.end(), {{r, y0}, {r, y1}});
    prof.push_back({0, y1});
    return lathe(prof, segments);
}

Mat4 frameY(Vec3 at, Vec3 dir) {
    const Vec3 y = normalize(dir);
    const Vec3 x = normalize(std::abs(y.y) < 0.9f ? cross(y, Vec3{0, 1, 0}) : cross(y, Vec3{1, 0, 0}));
    const Vec3 z = cross(x, y);
    Mat4 m;
    m(0, 0) = x.x, m(1, 0) = x.y, m(2, 0) = x.z;
    m(0, 1) = y.x, m(1, 1) = y.y, m(2, 1) = y.z;
    m(0, 2) = z.x, m(1, 2) = z.y, m(2, 2) = z.z;
    m(0, 3) = at.x, m(1, 3) = at.y, m(2, 3) = at.z;
    return m;
}

Soup rivet(Vec3 pos, Vec3 n, float r, int segments) {
    const Soup d = lathe({{0, -r * 0.3f}, {r, -r * 0.3f}, {r, 0}, {r * 0.8f, r * 0.42f}, {r * 0.42f, r * 0.62f}, {0, r * 0.66f}}, segments);
    Soup s;
    s.append(d, frameY(pos, n));
    return s;
}

Soup plate(const SurfaceFn& f, int nu, int nv, float thick, float rim, unsigned rimMask, int rimSegments) {
    Soup s;
    const int cu = nu + 1, cv = nv + 1;
    std::vector<Vec3> P(size_t(cu * cv)), N(size_t(cu * cv));
    for (int j = 0; j < cv; ++j)
        for (int i = 0; i < cu; ++i) f(float(i) / float(nu), float(j) / float(nv), P[size_t(j * cu + i)], N[size_t(j * cu + i)]);
    auto at = [&](int i, int j) { return size_t(j * cu + i); };
    auto outer = [&](int i, int j) { return P[at(i, j)] + normalize(N[at(i, j)]) * thick; };
    for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i) {
            const Vec3 want = N[at(i, j)] + N[at(i + 1, j + 1)];
            s.quadFacing(outer(i, j), outer(i + 1, j), outer(i + 1, j + 1), outer(i, j + 1), want);
            s.quadFacing(P[at(i, j)], P[at(i + 1, j)], P[at(i + 1, j + 1)], P[at(i, j + 1)], -want);
        }
    const Vec3 mid = P[at(nu / 2, nv / 2)];
    auto wall = [&](int i0, int j0, int i1, int j1) {
        const Vec3 m = (P[at(i0, j0)] + P[at(i1, j1)]) * 0.5f;
        s.quadFacing(P[at(i0, j0)], P[at(i1, j1)], outer(i1, j1), outer(i0, j0), m - mid);
    };
    for (int i = 0; i < nu; ++i) wall(i, 0, i + 1, 0), wall(i, nv, i + 1, nv);
    for (int j = 0; j < nv; ++j) wall(0, j, 0, j + 1), wall(nu, j, nu, j + 1);
    if (rim > 0) {
        const std::vector<Vec2> tube = circle(rim, rimSegments);
        auto border = [&](int b) {
            std::vector<Vec3> path;
            const int cnt = (b % 2 == 0) ? cu : cv;
            for (int k = 0; k < cnt; ++k) {
                const int i = b == 0 ? k : b == 1 ? nu : b == 2 ? nu - k : 0;
                const int j = b == 0 ? 0 : b == 1 ? k : b == 2 ? nv : nv - k;
                // centre the roll on the edge, raised half a radius over the outer face
                path.push_back(P[at(i, j)] + normalize(N[at(i, j)]) * (thick * 0.5f + rim * 0.3f));
            }
            Soup t = sweep(tube, path, false, N[at(nu / 2, nv / 2)]);
            s.append(t);
        };
        for (int b = 0; b < 4; ++b)
            if (rimMask & (1u << b)) border(b);
    }
    return s;
}

std::vector<std::pair<Vec3, Vec3>> plateBorder(const SurfaceFn& f, int border, int count, float thick, float inset) {
    std::vector<std::pair<Vec3, Vec3>> out;
    for (int k = 0; k < count; ++k) {
        const float t = (float(k) + 0.5f) / float(count);
        const float u = border == 0 ? t : border == 1 ? 1 - inset : border == 2 ? 1 - t : inset;
        const float v = border == 0 ? inset : border == 1 ? t : border == 2 ? 1 - inset : 1 - t;
        Vec3 p, n;
        f(u, v, p, n);
        n = normalize(n);
        out.push_back({p + n * thick, n});
    }
    return out;
}

Trimmed trimmedPlate(const SurfaceFn& f, const KeepFn& keep, int nu, int nv, float thick, bool wrapU) {
    Trimmed out;
    const int cu = nu + 1, cv = nv + 1;
    std::vector<float> K(size_t(cu * cv));
    for (int j = 0; j < cv; ++j)
        for (int i = 0; i < cu; ++i) K[size_t(j * cu + i)] = (wrapU && i == nu) ? keep(0.0f, float(j) / float(nv)) : keep(float(i) / float(nu), float(j) / float(nv));
    auto k = [&](int i, int j) { return K[size_t(j * cu + i)]; };
    // 2D vertices (u, v), deduplicated on a fine grid (u wrapped)
    std::map<std::pair<int64_t, int64_t>, uint32_t> vid;
    std::vector<Vec2> uv;
    auto vert = [&](Vec2 p) {
        if (wrapU && p.x >= 1.0f - 1e-6f) p.x = 0.0f;
        const auto key = std::make_pair(int64_t(std::llround(double(p.x) * 1e6)), int64_t(std::llround(double(p.y) * 1e6)));
        const auto it = vid.find(key);
        if (it != vid.end()) return it->second;
        uv.push_back(p);
        return vid[key] = uint32_t(uv.size() - 1);
    };
    std::vector<uint32_t> tris;
    auto cross0 = [](Vec2 a, float ka, Vec2 b, float kb) {
        // canonical order so both cells sharing the edge compute the same point
        if (a.x > b.x || (a.x == b.x && a.y > b.y)) std::swap(a, b), std::swap(ka, kb);
        const float t = ka / (ka - kb);
        return a + (b - a) * std::clamp(t, 0.0f, 1.0f);
    };
    for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i) {
            const Vec2 c[4] = {{float(i) / float(nu), float(j) / float(nv)}, {float(i + 1) / float(nu), float(j) / float(nv)},
                               {float(i + 1) / float(nu), float(j + 1) / float(nv)}, {float(i) / float(nu), float(j + 1) / float(nv)}};
            const float kc[4] = {k(i, j), k(i + 1, j), k(i + 1, j + 1), k(i, j + 1)};
            const int in = (kc[0] > 0) + (kc[1] > 0) + (kc[2] > 0) + (kc[3] > 0);
            if (in == 0) continue;
            auto emit = [&](const std::vector<Vec2>& poly) {
                if (poly.size() < 3) return;
                const uint32_t a0 = vert(poly[0]);
                for (size_t q = 1; q + 1 < poly.size(); ++q) tris.insert(tris.end(), {a0, vert(poly[q]), vert(poly[q + 1])});
            };
            const bool saddle = in == 2 && (kc[0] > 0) == (kc[2] > 0);
            if (saddle && (kc[0] + kc[1] + kc[2] + kc[3]) * 0.25f <= 0) {  // two separate corners
                for (int q = 0; q < 4; ++q) {
                    if (kc[q] <= 0) continue;
                    const int p0 = (q + 3) % 4, p1 = (q + 1) % 4;
                    emit({cross0(c[p0], kc[p0], c[q], kc[q]), c[q], cross0(c[q], kc[q], c[p1], kc[p1])});
                }
                continue;
            }
            std::vector<Vec2> poly;
            for (int q = 0; q < 4; ++q) {
                const int n = (q + 1) % 4;
                if (kc[q] > 0) poly.push_back(c[q]);
                if ((kc[q] > 0) != (kc[n] > 0)) poly.push_back(cross0(c[q], kc[q], c[n], kc[n]));
            }
            emit(poly);
        }
    // surface samples per 2D vertex
    std::vector<Vec3> P(uv.size()), N(uv.size());
    for (size_t q = 0; q < uv.size(); ++q) {
        f(uv[q].x, uv[q].y, P[q], N[q]);
        N[q] = normalize(N[q]);
    }
    Soup& s = out.soup;
    for (size_t t = 0; t + 2 < tris.size(); t += 3) {
        const uint32_t a = tris[t], b = tris[t + 1], c = tris[t + 2];
        const Vec3 want = N[a] + N[b] + N[c];
        auto face = [&](Vec3 pa, Vec3 pb, Vec3 pc, Vec3 w) {
            if (dot(cross(pb - pa, pc - pa), w) >= 0) s.tri(s.add(pa), s.add(pb), s.add(pc));
            else s.tri(s.add(pa), s.add(pc), s.add(pb));
        };
        face(P[a] + N[a] * thick, P[b] + N[b] * thick, P[c] + N[c] * thick, want);
        face(P[a], P[b], P[c], -want);
    }
    // border: directed edges used once (2D triangles are counter-clockwise in (u, v) unless the domain is mirrored)
    std::map<std::pair<uint32_t, uint32_t>, int> use;
    for (size_t t = 0; t + 2 < tris.size(); t += 3)
        for (int e = 0; e < 3; ++e) use[{tris[t + size_t(e)], tris[t + size_t((e + 1) % 3)]}]++;
    std::map<uint32_t, uint32_t> next;
    for (const auto& [e, n] : use)
        if (!use.count({e.second, e.first})) next[e.first] = e.second;
    for (const auto& [a, b] : next) {
        // wall, facing away from the plate: towards the side of the edge no triangle covers
        const Vec3 mid = (P[a] + P[b]) * 0.5f;
        Vec2 ub = uv[b];
        if (wrapU && ub.x - uv[a].x > 0.5f) ub.x -= 1.0f;  // across the seam: unwrap
        if (wrapU && uv[a].x - ub.x > 0.5f) ub.x += 1.0f;
        const Vec2 d = ub - uv[a];
        float su = (uv[a].x + ub.x) * 0.5f + d.y * 0.01f;
        su = wrapU ? su - std::floor(su) : std::clamp(su, 0.0f, 1.0f);
        Vec3 pr, nr;
        f(su, std::clamp((uv[a].y + ub.y) * 0.5f - d.x * 0.01f, 0.0f, 1.0f), pr, nr);
        Vec3 want = pr - mid;  // right of a CCW border = outside
        if (length(want) < 1e-9f) want = mid - (P[a] + P[b] + N[a] * thick) * 0.5f;
        s.quadFacing(P[a], P[b], P[b] + N[b] * thick, P[a] + N[a] * thick, want);
    }
    // chain the border loops
    std::map<uint32_t, bool> done;
    for (const auto& [start, unused] : next) {
        (void)unused;
        if (done[start]) continue;
        std::vector<std::pair<Vec3, Vec3>> loop;
        std::vector<Vec2> luv;
        uint32_t cur = start;
        for (size_t guard = 0; guard <= next.size() && !done[cur]; ++guard) {
            done[cur] = true;
            loop.push_back({P[cur] + N[cur] * thick, N[cur]});
            luv.push_back(uv[cur]);
            const auto it = next.find(cur);
            if (it == next.end()) break;
            cur = it->second;
        }
        if (loop.size() >= 3) {
            out.borders.push_back(std::move(loop));
            out.borderUV.push_back(std::move(luv));
        }
    }
    return out;
}

Soup profileAlong(const std::vector<std::pair<Vec3, Vec3>>& loop, const std::vector<Vec2>& uv, const std::vector<Vec2>& tube,
                  const std::function<bool(Vec2)>& on, float lift);

Soup rimAlong(const std::vector<std::pair<Vec3, Vec3>>& loop, const std::vector<Vec2>& uv, float r, const std::function<bool(Vec2)>& on, float lift,
              int segments) {
    return profileAlong(loop, uv, circle(r, segments), on, lift);
}

Soup barAlong(const std::vector<std::pair<Vec3, Vec3>>& loop, const std::vector<Vec2>& uv, float width, float height,
              const std::function<bool(Vec2)>& on, float lift) {
    return profileAlong(loop, uv, roundRect(width, height, 0.0f), on, lift);
}

Soup profileAlong(const std::vector<std::pair<Vec3, Vec3>>& loop, const std::vector<Vec2>& uv, const std::vector<Vec2>& tube,
                  const std::function<bool(Vec2)>& on, float lift) {
    Soup s;
    const size_t n = loop.size();
    if (n < 3) return s;
    bool all = true;
    for (size_t i = 0; i < n && all; ++i) all = on(uv[i]);
    if (all) {  // closed ring
        std::vector<Vec3> path;
        for (const auto& [p, nn] : loop) path.push_back(p + nn * lift);
        s.append(sweep(tube, path, true, loop[0].second));
        return s;
    }
    // open runs: start after a point that is off
    size_t first = 0;
    while (on(uv[first])) ++first;
    std::vector<Vec3> run;
    Vec3 up{0, 1, 0};
    for (size_t k = 1; k <= n; ++k) {
        const size_t i = (first + k) % n;
        if (on(uv[i])) {
            run.push_back(loop[i].first + loop[i].second * lift);
            up = loop[i].second;
        }
        if ((!on(uv[i]) || k == n) && run.size() >= 2) {
            s.append(sweep(tube, run, false, up));
            run.clear();
        } else if (!on(uv[i])) run.clear();
    }
    return s;
}

}  // namespace mm::hs
