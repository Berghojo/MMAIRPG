#include "game/sim/nav.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>

namespace game {
using namespace mm;

namespace {
/** Townsfolk walk the shortest way in their neighbourhood; across the city a good way found quickly will do. */
constexpr float EXACT_WITHIN = 150.0f, FAR_EAGERNESS = 4.0f;
float det(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
Vec2 perp(Vec2 v) { return {-v.y, v.x}; }  // left of v (x right, y = z forward)
float absSq(Vec2 v) { return dot(v, v); }
}  // namespace

// ------------------------------------------------------------------ synthetic town (tests)

CityNav makeTestTown(Vec2 origin, int nx, int nz, float block) {
    using N = CityNav;
    N nav;
    const float street = 9.0f, inset = 1.25f, pitch = block + street;
    auto node = [&](Vec2 p, N::NodeKind k) {
        nav.nodes.push_back({p, k});
        return int(nav.nodes.size() - 1);
    };
    auto edge = [&](int a, int b, float w, N::EdgeKind k) { nav.edges.push_back({a, b, w, k}); };
    std::vector<std::array<int, 4>> corner(size_t(nx * nz));
    const int plaza = (nz / 2) * nx + nx / 2;
    int doorKind = 0;
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i < nx; ++i) {
            const int b = j * nx + i;
            const Vec2 lo = origin + Vec2{float(i) * pitch, float(j) * pitch}, hi = lo + Vec2{block, block};
            const Vec2 c[4] = {{lo.x - inset, lo.y - inset}, {hi.x + inset, lo.y - inset}, {hi.x + inset, hi.y + inset}, {lo.x - inset, hi.y + inset}};
            for (int k = 0; k < 4; ++k) corner[size_t(b)][size_t(k)] = node(c[k], N::NodeKind::Sidewalk);
            // south side: split in the middle for a door
            const int mid = node({(lo.x + hi.x) * 0.5f, lo.y - inset}, N::NodeKind::Sidewalk);
            edge(corner[size_t(b)][0], mid, 2.5f, N::EdgeKind::Sidewalk);
            edge(mid, corner[size_t(b)][1], 2.5f, N::EdgeKind::Sidewalk);
            for (int k = 1; k < 4; ++k) edge(corner[size_t(b)][size_t(k)], corner[size_t(b)][size_t((k + 1) % 4)], 2.5f, N::EdgeKind::Sidewalk);
            for (int k = 0; k < 4; ++k)  // lamp posts at the kerb of every corner
                nav.pois.push_back({c[k] + normalize(c[k] - (lo + hi) * 0.5f) * 0.9f, 0, N::PoiKind::LampPost, -1, corner[size_t(b)][size_t(k)]});
            if (b == plaza) {  // walkable square with stalls and benches
                const Vec2 q[4] = {lo + Vec2{block * 0.25f, block * 0.25f}, lo + Vec2{block * 0.75f, block * 0.25f}, lo + Vec2{block * 0.75f, block * 0.75f},
                                   lo + Vec2{block * 0.25f, block * 0.75f}};
                int ring[4];
                for (int k = 0; k < 4; ++k) ring[k] = node(q[k], N::NodeKind::Plaza);
                for (int k = 0; k < 4; ++k) {
                    edge(ring[k], ring[(k + 1) % 4], 4.0f, N::EdgeKind::Sidewalk);
                    edge(ring[k], corner[size_t(b)][size_t(k)], 4.0f, N::EdgeKind::Sidewalk);
                    nav.pois.push_back({q[k] + Vec2{0, 1.9f}, PI, N::PoiKind::MarketStall, -1, ring[k]});
                    nav.pois.push_back({q[k] + Vec2{1.5f, -1.0f}, 0, N::PoiKind::Bench, -1, ring[k]});
                }
                nav.pois.push_back({q[0] + Vec2{-1.4f, 0}, 0, N::PoiKind::GuardPost, -1, ring[0]});
            } else {
                const N::PoiKind k = doorKind % 3 == 0 ? N::PoiKind::TavernDoor : doorKind % 3 == 1 ? N::PoiKind::WorkshopDoor : N::PoiKind::FactoryGate;
                ++doorKind;
                const int d = node({(lo.x + hi.x) * 0.5f, lo.y + 0.6f}, N::NodeKind::Door);
                edge(d, mid, 1.4f, N::EdgeKind::Stairs);
                nav.pois.push_back({{(lo.x + hi.x) * 0.5f, lo.y + 0.6f}, 0, k, b, d});
            }
        }
    // crossings between neighbouring blocks (across the street)
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i < nx; ++i) {
            const auto& c = corner[size_t(j * nx + i)];
            if (i + 1 < nx) {
                const auto& r = corner[size_t(j * nx + i + 1)];
                edge(c[1], r[0], 3.0f, N::EdgeKind::Crossing);
                edge(c[2], r[3], 3.0f, N::EdgeKind::Crossing);
            }
            if (j + 1 < nz) {
                const auto& u = corner[size_t((j + 1) * nx + i)];
                edge(c[3], u[0], 3.0f, N::EdgeKind::Crossing);
                edge(c[2], u[1], 3.0f, N::EdgeKind::Crossing);
            }
        }
    nav.pois.push_back({nav.nodes[size_t(corner[0][1])].pos + Vec2{0, -1.0f}, PI, N::PoiKind::TramStop, -1, corner[0][1]});
    nav.pois.push_back({nav.nodes[size_t(corner[size_t(nx * nz - 1)][2])].pos + Vec2{1, 1}, 0, N::PoiKind::GuardPost, -1,
                        corner[size_t(nx * nz - 1)][2]});
    return nav;
}

// ------------------------------------------------------------------ graph

NavGraph::NavGraph(const CityNav& nav) : nav_(nav) {
    const int n = int(nav_.nodes.size());
    std::vector<int> deg(size_t(n) + 1, 0);
    for (const CityNav::Edge& e : nav_.edges) {
        if (e.a < 0 || e.b < 0 || e.a >= n || e.b >= n || e.a == e.b) continue;
        deg[size_t(e.a)]++, deg[size_t(e.b)]++;
    }
    arcStart_.assign(size_t(n) + 1, 0);
    for (int i = 0; i < n; ++i) arcStart_[size_t(i) + 1] = arcStart_[size_t(i)] + deg[size_t(i)];
    arcs_.resize(size_t(arcStart_[size_t(n)]));
    std::vector<int> fill(arcStart_.begin(), arcStart_.end() - 1);
    for (const CityNav::Edge& e : nav_.edges) {
        if (e.a < 0 || e.b < 0 || e.a >= n || e.b >= n || e.a == e.b) continue;
        const float len = length(nav_.nodes[size_t(e.b)].pos - nav_.nodes[size_t(e.a)].pos);
        // pedestrians keep off the roadway; crossings are fine but not free
        const float mul = e.kind == CityNav::EdgeKind::Street ? 3.0f : e.kind == CityNav::EdgeKind::Crossing ? 1.15f : 1.0f;
        arcs_[size_t(fill[size_t(e.a)]++)] = {e.b, len, len * mul, e.width};
        arcs_[size_t(fill[size_t(e.b)]++)] = {e.a, len, len * mul, e.width};
    }
    // grid of nodes
    if (n == 0) return;
    float x1 = -1e30f, z1 = -1e30f;
    x0_ = z0_ = 1e30f;
    for (const auto& nd : nav_.nodes) {
        x0_ = std::min(x0_, nd.pos.x), z0_ = std::min(z0_, nd.pos.y);
        x1 = std::max(x1, nd.pos.x), z1 = std::max(z1, nd.pos.y);
    }
    gw_ = int((x1 - x0_) / cell_) + 1, gh_ = int((z1 - z0_) / cell_) + 1;
    gridStart_.assign(size_t(gw_ * gh_) + 1, 0);
    auto cellOf = [&](Vec2 p) { return std::clamp(int((p.y - z0_) / cell_), 0, gh_ - 1) * gw_ + std::clamp(int((p.x - x0_) / cell_), 0, gw_ - 1); };
    for (const auto& nd : nav_.nodes) gridStart_[size_t(cellOf(nd.pos)) + 1]++;
    for (size_t c = 1; c < gridStart_.size(); ++c) gridStart_[c] += gridStart_[c - 1];
    gridItems_.resize(size_t(n));
    std::vector<int> f(gridStart_.begin(), gridStart_.end() - 1);
    for (int i = 0; i < n; ++i) gridItems_[size_t(f[size_t(cellOf(nav_.nodes[size_t(i)].pos))]++)] = i;
    g_.assign(size_t(n), 0);
    parent_.assign(size_t(n), -1);
    stamp_.assign(size_t(n), 0);
}

int NavGraph::nearestNode(Vec2 p) const {
    if (nav_.nodes.empty()) return -1;
    const int cx = std::clamp(int((p.x - x0_) / cell_), 0, gw_ - 1), cz = std::clamp(int((p.y - z0_) / cell_), 0, gh_ - 1);
    int best = -1;
    float bd = 1e30f;
    for (int r = 0; r < std::max(gw_, gh_); ++r) {
        for (int z = cz - r; z <= cz + r; ++z)
            for (int x = cx - r; x <= cx + r; ++x) {
                if (x < 0 || z < 0 || x >= gw_ || z >= gh_ || (std::abs(x - cx) != r && std::abs(z - cz) != r)) continue;
                const int c = z * gw_ + x;
                for (int k = gridStart_[size_t(c)]; k < gridStart_[size_t(c) + 1]; ++k) {
                    const int i = gridItems_[size_t(k)];
                    const float d = absSq(nav_.nodes[size_t(i)].pos - p);
                    if (d < bd || (d == bd && i < best)) bd = d, best = i;
                }
            }
        // every node in a ring further out is at least r * cell away
        if (best >= 0 && std::sqrt(bd) <= float(r) * cell_) break;
    }
    return best;
}

void NavGraph::nodesNear(Vec2 p, float radius, std::vector<int>& out) const {
    if (nav_.nodes.empty()) return;
    const size_t first = out.size();
    const int x0 = std::clamp(int((p.x - radius - x0_) / cell_), 0, gw_ - 1), x1 = std::clamp(int((p.x + radius - x0_) / cell_), 0, gw_ - 1);
    const int z0 = std::clamp(int((p.y - radius - z0_) / cell_), 0, gh_ - 1), z1 = std::clamp(int((p.y + radius - z0_) / cell_), 0, gh_ - 1);
    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x) {
            const int c = z * gw_ + x;
            for (int k = gridStart_[size_t(c)]; k < gridStart_[size_t(c) + 1]; ++k)
                if (absSq(nav_.nodes[size_t(gridItems_[size_t(k)])].pos - p) <= radius * radius) out.push_back(gridItems_[size_t(k)]);
        }
    std::sort(out.begin() + std::ptrdiff_t(first), out.end(), [&](int a, int b) {
        const float da = absSq(nav_.nodes[size_t(a)].pos - p), db = absSq(nav_.nodes[size_t(b)].pos - p);
        return da < db || (da == db && a < b);
    });
}

float NavGraph::edgeWidth(int a, int b) const {
    for (int k = arcStart_[size_t(a)]; k < arcStart_[size_t(a) + 1]; ++k)
        if (arcs_[size_t(k)].to == b) return arcs_[size_t(k)].width;
    return 0;
}

bool NavGraph::route(int from, int to, std::vector<int>& nodes) {
    nodes.clear();
    const int n = nodeCount();
    if (from < 0 || to < 0 || from >= n || to >= n) return false;
    stats.searches++;
    const uint64_t key = uint64_t(uint32_t(from)) << 32 | uint32_t(to);
    if (auto it = cache_.find(key); it != cache_.end()) {
        stats.cacheHits++;
        nodes = it->second;
        return !nodes.empty();
    }
    ++stampId_;
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    const Vec2 goal = nav_.nodes[size_t(to)].pos;
    const float eagerness = length(nav_.nodes[size_t(from)].pos - goal) > EXACT_WITHIN ? FAR_EAGERNESS : 1.0f;
    auto h = [&](int i) { return eagerness * length(nav_.nodes[size_t(i)].pos - goal); };
    g_[size_t(from)] = 0, parent_[size_t(from)] = -1, stamp_[size_t(from)] = stampId_;
    open.push({h(from), from});
    bool found = false;
    while (!open.empty()) {
        const auto [f, u] = open.top();
        open.pop();
        if (f > g_[size_t(u)] + h(u) + 1e-4f) continue;  // stale entry
        stats.expanded++;
        if (u == to) {
            found = true;
            break;
        }
        for (int k = arcStart_[size_t(u)]; k < arcStart_[size_t(u) + 1]; ++k) {
            const Arc& a = arcs_[size_t(k)];
            const float g = g_[size_t(u)] + a.cost;
            if (stamp_[size_t(a.to)] == stampId_ && g >= g_[size_t(a.to)]) continue;
            stamp_[size_t(a.to)] = stampId_;
            g_[size_t(a.to)] = g;
            parent_[size_t(a.to)] = u;
            open.push({g + h(a.to), a.to});
        }
    }
    if (found)
        for (int v = to; v >= 0; v = parent_[size_t(v)]) nodes.push_back(v);
    std::reverse(nodes.begin(), nodes.end());
    if (cache_.size() > 8192) cache_.clear();  // results do not depend on the cache: determinism is kept
    cache_[key] = nodes;
    return found;
}

float NavGraph::routeLength(const std::vector<int>& nodes) const {
    float l = 0;
    for (size_t i = 1; i < nodes.size(); ++i) l += length(nodePos(nodes[i]) - nodePos(nodes[i - 1]));
    return l;
}

bool NavGraph::findPath(Vec2 from, int goalNode, Vec2 goal, float radius, float keepRight, std::vector<Vec2>& out) {
    out.clear();
    std::vector<int> nodes;
    const int start = nearestNode(from);
    if (!route(start, goalNode, nodes)) return false;
    // drop a first node that lies behind us (we usually stand on the first edge already)
    if (nodes.size() >= 2) {
        const Vec2 a = nodePos(nodes[0]), b = nodePos(nodes[1]);
        if (dot(from - a, b - a) > 0 && dot(from - b, a - b) > 0) nodes.erase(nodes.begin());
    }
    // corridor portals at the nodes: miter of the two adjoining lanes, shrunk by the agent radius
    struct Portal {
        Vec2 left, right;
    };
    std::vector<Portal> portals;
    portals.push_back({from, from});
    std::vector<Vec2> pts{from};
    for (int n : nodes) pts.push_back(nodePos(n));
    pts.push_back(goal);
    for (size_t i = 1; i + 1 < pts.size(); ++i) {
        const Vec2 p = pts[i];
        const Vec2 d1 = normalize(p - pts[i - 1]), d2 = normalize(pts[i + 1] - p);
        // lane widths of the adjoining edges (the legs to `from` / `goal` take the neighbouring edge's)
        const size_t k = i - 1;  // index into nodes
        float w1 = k > 0 ? edgeWidth(nodes[k - 1], nodes[k]) : 0, w2 = k + 1 < nodes.size() ? edgeWidth(nodes[k], nodes[k + 1]) : 0;
        if (w1 <= 0) w1 = w2 > 0 ? w2 : 1.0f;
        if (w2 <= 0) w2 = w1;
        Vec2 nrm = perp(d1) + perp(d2);
        if (absSq(d1) < 1e-8f) nrm = perp(d2);
        if (absSq(d2) < 1e-8f) nrm = perp(d1);
        if (absSq(nrm) < 1e-6f) nrm = perp(d1);  // U-turn
        nrm = normalize(nrm);
        const float cosHalf = std::max(0.4f, std::abs(dot(nrm, absSq(d1) > 1e-8f ? perp(d1) : perp(d2))));
        const float half = std::max(0.0f, std::min(w1, w2) * 0.5f - radius) / cosHalf;
        // keep right: the left side of the corridor is cut away
        const float leftHalf = half * (1.0f - std::clamp(keepRight, 0.0f, 0.95f));
        portals.push_back({p + nrm * leftHalf, p - nrm * half});
    }
    portals.push_back({goal, goal});

    // simple stupid funnel algorithm (Mononen); area2 > 0 means c lies to the right of a->b
    auto area2 = [](Vec2 a, Vec2 b, Vec2 c) { return det(c - a, b - a); };
    auto same = [](Vec2 a, Vec2 b) { return absSq(a - b) < 1e-6f; };
    Vec2 apex = portals[0].left, left = portals[0].left, right = portals[0].right;
    size_t apexI = 0, leftI = 0, rightI = 0;
    out.push_back(apex);
    for (size_t i = 1; i < portals.size(); ++i) {
        const Vec2 l = portals[i].left, r = portals[i].right;
        if (area2(apex, right, r) <= 0) {  // tighten the right side
            if (same(apex, right) || area2(apex, left, r) > 0) {
                right = r, rightI = i;
            } else {  // right crossed left: left is a corner
                out.push_back(left);
                apex = left, apexI = leftI;
                right = left = apex, rightI = leftI = apexI;
                i = apexI;
                continue;
            }
        }
        if (area2(apex, left, l) >= 0) {  // tighten the left side
            if (same(apex, left) || area2(apex, right, l) < 0) {
                left = l, leftI = i;
            } else {
                out.push_back(right);
                apex = right, apexI = rightI;
                right = left = apex, rightI = leftI = apexI;
                i = apexI;
                continue;
            }
        }
    }
    if (!same(out.back(), goal)) out.push_back(goal);
    // drop the starting point (we are there)
    if (out.size() > 1) out.erase(out.begin());
    return true;
}

// ------------------------------------------------------------------ spatial hash

void SpatialHash::build(const std::vector<Vec2>& points, float cell) {
    points_ = &points;
    cell_ = cell;
    if (points.empty()) {
        w_ = h_ = 0;
        return;
    }
    float x1 = -1e30f, z1 = -1e30f;
    x0_ = z0_ = 1e30f;
    for (const Vec2& p : points) x0_ = std::min(x0_, p.x), z0_ = std::min(z0_, p.y), x1 = std::max(x1, p.x), z1 = std::max(z1, p.y);
    w_ = std::min(512, int((x1 - x0_) / cell_) + 1), h_ = std::min(512, int((z1 - z0_) / cell_) + 1);
    start_.assign(size_t(w_ * h_) + 1, 0);
    cellOf_.resize(points.size());
    for (size_t i = 0; i < points.size(); ++i) {
        cellOf_[i] = cellZ(points[i].y) * w_ + cellX(points[i].x);
        start_[size_t(cellOf_[i]) + 1]++;
    }
    for (size_t c = 1; c < start_.size(); ++c) start_[c] += start_[c - 1];
    items_.resize(points.size());
    // stable fill: walk backwards with end cursors so items stay sorted by index within a cell
    std::vector<int>& cur = cellOf_;
    std::vector<int> end(start_.begin() + 1, start_.end());
    for (size_t i = points.size(); i-- > 0;) items_[size_t(--end[size_t(cur[i])])] = int(i);
}

// ------------------------------------------------------------------ ORCA

namespace {
struct Line {
    Vec2 point, dir;
};

bool lp1(const std::vector<Line>& lines, size_t no, float radius, Vec2 opt, bool dirOpt, Vec2& result) {
    const float dp = dot(lines[no].point, lines[no].dir);
    const float disc = dp * dp + radius * radius - absSq(lines[no].point);
    if (disc < 0) return false;
    const float sq = std::sqrt(disc);
    float tl = -dp - sq, tr = -dp + sq;
    for (size_t i = 0; i < no; ++i) {
        const float den = det(lines[no].dir, lines[i].dir), num = det(lines[i].dir, lines[no].point - lines[i].point);
        if (std::abs(den) <= 1e-5f) {
            if (num < 0) return false;
            continue;
        }
        const float t = num / den;
        if (den >= 0) tr = std::min(tr, t);
        else tl = std::max(tl, t);
        if (tl > tr) return false;
    }
    if (dirOpt) result = lines[no].point + lines[no].dir * (dot(opt, lines[no].dir) > 0 ? tr : tl);
    else result = lines[no].point + lines[no].dir * std::clamp(dot(lines[no].dir, opt - lines[no].point), tl, tr);
    return true;
}

size_t lp2(const std::vector<Line>& lines, float radius, Vec2 opt, bool dirOpt, Vec2& result) {
    if (dirOpt) result = opt * radius;
    else if (absSq(opt) > radius * radius) result = normalize(opt) * radius;
    else result = opt;
    for (size_t i = 0; i < lines.size(); ++i)
        if (det(lines[i].dir, lines[i].point - result) > 0) {
            const Vec2 temp = result;
            if (!lp1(lines, i, radius, opt, dirOpt, result)) {
                result = temp;
                return i;
            }
        }
    return lines.size();
}

void lp3(const std::vector<Line>& lines, size_t begin, float radius, Vec2& result) {
    float distance = 0;
    std::vector<Line> proj;
    for (size_t i = begin; i < lines.size(); ++i) {
        if (det(lines[i].dir, lines[i].point - result) <= distance) continue;
        proj.clear();
        for (size_t j = 0; j < i; ++j) {
            Line l;
            const float d = det(lines[i].dir, lines[j].dir);
            if (std::abs(d) <= 1e-5f) {
                if (dot(lines[i].dir, lines[j].dir) > 0) continue;
                l.point = (lines[i].point + lines[j].point) * 0.5f;
            } else {
                l.point = lines[i].point + lines[i].dir * (det(lines[j].dir, lines[i].point - lines[j].point) / d);
            }
            l.dir = normalize(lines[j].dir - lines[i].dir);
            proj.push_back(l);
        }
        const Vec2 temp = result;
        if (lp2(proj, radius, Vec2{-lines[i].dir.y, lines[i].dir.x}, true, result) < proj.size()) result = temp;
        distance = det(lines[i].dir, lines[i].point - result);
    }
}
}  // namespace

Vec2 orcaVelocity(Vec2 pos, Vec2 vel, float radius, Vec2 preferred, float maxSpeed, const OrcaAgent* others, int count, float dt) {
    thread_local std::vector<Line> lines;
    lines.clear();
    for (int k = 0; k < count; ++k) {
        const OrcaAgent& o = others[k];
        const Vec2 relPos = o.pos - pos, relVel = vel - o.vel;
        const float distSq = absSq(relPos), r = radius + o.radius, rSq = r * r;
        const float invT = 1.0f / o.horizon;
        Line line;
        Vec2 u;
        if (distSq > rSq) {
            const Vec2 w = relVel - relPos * invT;
            const float wLenSq = absSq(w), dp1 = dot(w, relPos);
            if (dp1 < 0 && dp1 * dp1 > rSq * wLenSq) {  // project on the cut-off circle
                const float wLen = std::sqrt(wLenSq);
                const Vec2 unitW = w * (1.0f / wLen);
                line.dir = {unitW.y, -unitW.x};
                u = unitW * (r * invT - wLen);
            } else {  // project on a leg
                const float leg = std::sqrt(distSq - rSq);
                if (det(relPos, w) > 0) line.dir = Vec2{relPos.x * leg - relPos.y * r, relPos.x * r + relPos.y * leg} * (1.0f / distSq);
                else line.dir = Vec2{relPos.x * leg + relPos.y * r, -relPos.x * r + relPos.y * leg} * (-1.0f / distSq);
                u = line.dir * dot(relVel, line.dir) - relVel;
            }
        } else {  // already overlapping: resolve within this step
            const float invDt = 1.0f / dt;
            const Vec2 w = relVel - relPos * invDt;
            const float wLen = length(w);
            const Vec2 unitW = wLen > 1e-6f ? w * (1.0f / wLen) : normalize(Vec2{-relPos.x, -relPos.y} + Vec2{1e-3f, 0});
            line.dir = {unitW.y, -unitW.x};
            u = unitW * (r * invDt - wLen);
        }
        line.point = vel + u * o.responsibility;
        lines.push_back(line);
    }
    Vec2 result;
    const size_t fail = lp2(lines, maxSpeed, preferred, false, result);
    if (fail < lines.size()) lp3(lines, fail, maxSpeed, result);
    return result;
}

}  // namespace game
