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
    float t1 = (bmin.x - o.x) * invDir.x;
    float t2 = (bmax.x - o.x) * invDir.x;
    float tmin = std::max(0.0f, std::min(t1, t2));
    float tmax = std::min(maxT, std::max(t1, t2));
    if (tmin > tmax) return false;
    t1 = (bmin.y - o.y) * invDir.y;
    t2 = (bmax.y - o.y) * invDir.y;
    tmin = std::max(tmin, std::min(t1, t2));
    tmax = std::min(tmax, std::max(t1, t2));
    if (tmin > tmax) return false;
    t1 = (bmin.z - o.z) * invDir.z;
    t2 = (bmax.z - o.z) * invDir.z;
    tmin = std::max(tmin, std::min(t1, t2));
    tmax = std::min(tmax, std::max(t1, t2));
    return tmin <= tmax;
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

int clipPolyY(const Vec3* in, int count, float planeY, bool keepAbove, Vec3* out) {
    int outCount = 0;
    for (int i = 0; i < count; ++i) {
        const Vec3 curr = in[i];
        const Vec3 next = in[(i + 1) % count];
        const float dCurr = keepAbove ? (curr.y - planeY) : (planeY - curr.y);
        const float dNext = keepAbove ? (next.y - planeY) : (planeY - next.y);
        const bool inCurr = dCurr >= 0.0f;
        const bool inNext = dNext >= 0.0f;
        if (inCurr) out[outCount++] = curr;
        if (inCurr != inNext) {
            const float denom = dCurr - dNext;
            const float t = std::abs(denom) > 1e-8f ? std::clamp(dCurr / denom, 0.0f, 1.0f) : 0.0f;
            out[outCount++] = curr + (next - curr) * t;
        }
    }
    return outCount;
}

bool pointInConvexXZ(Vec2 q, const Vec3* poly, int count) {
    if (count < 3) return false;
    float area2 = 0.0f;
    bool hasPos = false;
    bool hasNeg = false;
    for (int i = 0; i < count; ++i) {
        const Vec3& a = poly[i];
        const Vec3& b = poly[(i + 1) % count];
        area2 += a.x * b.z - b.x * a.z;
        const float cross2 = (b.x - a.x) * (q.y - a.z) - (b.z - a.z) * (q.x - a.x);
        if (cross2 > 1e-6f) hasPos = true;
        else if (cross2 < -1e-6f) hasNeg = true;
    }
    if (std::abs(area2) < 1e-5f) return false;
    return !(hasPos && hasNeg);
}

}

namespace {

constexpr float RUIN_FLOOR_ABOVE_CUT = 1.2f;
constexpr float WALKABLE_NY = 0.50f;
constexpr float CEILING_NY = -0.50f;
constexpr float CAPSULE_STEP_CLEARANCE = 0.55f;
constexpr float SUPPORT_DROP_THRESHOLD = 0.45f;
constexpr float GROUND_BOX_PAD = 1e-3f;
constexpr float GROUND_BARY_EPS = 5e-4f;
constexpr float COLUMN_SIZE = 6.0f;
constexpr float COLUMN_MARGIN = 0.8f;
constexpr float COLUMN_ROUNDING = 0.01f;
constexpr float FLT_BIG = std::numeric_limits<float>::max();

bool groundTri(Vec3 a, Vec3 b, Vec3 c, Vec3 n, float x, float z, float ceilY, float& bestY, Vec3& bestN) {
    if (n.y < WALKABLE_NY) return false;
    const float dx0 = b.x - a.x, dz0 = b.z - a.z;
    const float dx1 = c.x - a.x, dz1 = c.z - a.z;
    const float det = dx0 * dz1 - dx1 * dz0;
    if (std::abs(det) < 1e-7f) return false;
    const float rx = x - a.x, rz = z - a.z;
    const float u = (rx * dz1 - rz * dx1) / det;
    const float v = (dx0 * rz - dz0 * rx) / det;
    if (u < -GROUND_BARY_EPS || v < -GROUND_BARY_EPS || u + v > 1.0f + GROUND_BARY_EPS) return false;
    const float y = a.y + u * (b.y - a.y) + v * (c.y - a.y);
    if (y > ceilY || y <= bestY) return false;
    bestY = y;
    bestN = n;
    return true;
}

bool pushTri(Vec3& p, Vec3 a, Vec3 b, Vec3 c, Vec3 n, Vec3 tmin, Vec3 tmax, float radius, float yMin, float yMax) {
    if (n.y >= WALKABLE_NY || n.y <= CEILING_NY) return false;
    if (p.x + radius < tmin.x || p.x - radius > tmax.x) return false;
    if (p.z + radius < tmin.z || p.z - radius > tmax.z) return false;
    if (yMax < tmin.y || yMin > tmax.y) return false;
    const Vec3 tri[3] = {a, b, c};
    Vec3 tmp[5];
    Vec3 poly[6];
    const int n1 = clipPolyY(tri, 3, yMin, true, tmp);
    if (n1 < 2) return false;
    const int count = clipPolyY(tmp, n1, yMax, false, poly);
    if (count < 2) return false;
    const Vec2 q2{p.x, p.z};
    if (pointInConvexXZ(q2, poly, count)) {
        const Vec2 hn{n.x, n.z};
        const float hLen = std::sqrt(hn.x * hn.x + hn.y * hn.y);
        if (hLen < 1e-4f) return false;
        const Vec2 dir = hn * (1.0f / hLen);
        float maxProj = 0.0f;
        for (int i = 0; i < count; ++i) {
            const float proj = (poly[i].x - p.x) * dir.x + (poly[i].z - p.z) * dir.y;
            maxProj = std::max(maxProj, proj);
        }
        const float push = std::min(maxProj + radius, radius * 2.5f);
        p.x += dir.x * push;
        p.z += dir.y * push;
        return true;
    }
    Vec2 bestCp{poly[0].x, poly[0].z};
    float bestD2 = FLT_BIG;
    for (int i = 0; i < count; ++i) {
        const Vec2 a2{poly[i].x, poly[i].z};
        const Vec2 b2{poly[(i + 1) % count].x, poly[(i + 1) % count].z};
        const Vec2 e = b2 - a2;
        const float e2 = dot(e, e);
        const float t = e2 > 1e-10f ? std::clamp(dot(q2 - a2, e) / e2, 0.0f, 1.0f) : 0.0f;
        const Vec2 cp = a2 + e * t;
        const Vec2 diff = q2 - cp;
        const float d2 = dot(diff, diff);
        if (d2 < bestD2) {
            bestD2 = d2;
            bestCp = cp;
        }
    }
    if (bestD2 >= radius * radius) return false;
    if (bestD2 < 1e-9f) {
        const Vec2 hn{n.x, n.z};
        const float hLen = std::sqrt(hn.x * hn.x + hn.y * hn.y);
        if (hLen < 1e-4f) return false;
        p.x += (hn.x / hLen) * radius;
        p.z += (hn.y / hLen) * radius;
        return true;
    }
    const float d = std::sqrt(bestD2);
    const float push = radius - d;
    p.x += ((p.x - bestCp.x) / d) * push;
    p.z += ((p.z - bestCp.y) / d) * push;
    return true;
}

Vec3 triNormal(Vec3 a, Vec3 b, Vec3 c) {
    const Vec3 cr = cross(b - a, c - a);
    const float l = std::sqrt(dot(cr, cr));
    return l > 1e-12f ? cr / l : Vec3{0, 1, 0};
}

Vec3 instanceNormal(const CollisionInstance& in, Vec3 n) {
    const float s2 = in.scaleXZ * in.scaleXZ, y2 = in.scaleY * in.scaleY;
    return normalize(in.xform.transformDir({n.x / s2, n.y / y2, n.z / s2}));
}

template <class Box, class Visit>
void walkBoxes(const std::vector<CollisionNode>& nodes, Box overlaps, Visit visit) {
    if (nodes.empty()) return;
    int stack[64];
    int sp = 0;
    stack[sp++] = 0;
    while (sp > 0) {
        const CollisionNode& nd = nodes[size_t(stack[--sp])];
        if (!overlaps(nd.bmin, nd.bmax)) continue;
        if (nd.count > 0) {
            for (int k = 0; k < nd.count; ++k) visit(nd.first + k);
        } else {
            if (nd.left >= 0) stack[sp++] = nd.left;
            if (nd.right >= 0) stack[sp++] = nd.right;
        }
    }
}

/** The entries in the order the tree reaches them, so that a query walks through memory in one direction. */
template <typename Entry>
std::vector<Entry> arranged(const std::vector<Entry>& entries, const std::vector<int>& order) {
    std::vector<Entry> sorted;
    sorted.reserve(entries.size());
    for (const int k : order) sorted.push_back(entries[size_t(k)]);
    return sorted;
}

}  // namespace

void MeshCollisionBvh::clear() {
    tris_.clear();
    placedProps_.clear();
    indices_.clear();
    nodes_.clear();
    instances_.clear();
    instanceIndices_.clear();
    instanceNodes_.clear();
    columns_.reset();
    terrain_.reset();
    terrainMaterials_.clear();
    bmin_ = bmax_ = Vec3{};
}

void MeshCollisionBvh::addMesh(const MeshData& mesh, const Mat4& xform, uint8_t flags, uint8_t material, int prop) {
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
        t.material = material;
        t.prop = prop;
        tris_.push_back(t);
    }
}

bool MeshCollisionBvh::addInstance(const MeshCollisionBvh* shape, const Mat4& xform, uint8_t flags, int building, int prop) {
    if (!shape || shape->nodes_.empty()) return false;
    const Vec3 c0{xform(0, 0), xform(1, 0), xform(2, 0)}, c1{xform(0, 1), xform(1, 1), xform(2, 1)}, c2{xform(0, 2), xform(1, 2), xform(2, 2)};
    const float sx = std::sqrt(dot(c0, c0)), sz = std::sqrt(dot(c2, c2));
    if (std::abs(c0.y) > 1e-4f || std::abs(c2.y) > 1e-4f || std::abs(c1.x) > 1e-4f || std::abs(c1.z) > 1e-4f || c1.y <= 1e-4f) return false;
    if (sx < 1e-4f || std::abs(sx - sz) > 1e-3f * sx) return false;
    CollisionInstance in;
    in.shape = shape;
    in.xform = xform;
    in.inverse = xform.inverse();
    in.scaleXZ = sx;
    in.scaleY = c1.y;
    in.flags = flags;
    in.building = building;
    in.prop = prop;
    const Vec3 lo = shape->nodes_[0].bmin, hi = shape->nodes_[0].bmax;
    in.bmin = Vec3{FLT_BIG, FLT_BIG, FLT_BIG};
    in.bmax = Vec3{-FLT_BIG, -FLT_BIG, -FLT_BIG};
    for (int k = 0; k < 8; ++k) {
        const Vec3 p = xform.transformPoint({(k & 1) ? hi.x : lo.x, (k & 2) ? hi.y : lo.y, (k & 4) ? hi.z : lo.z});
        in.bmin = vMin(in.bmin, p);
        in.bmax = vMax(in.bmax, p);
    }
    instances_.push_back(in);
    return true;
}

void MeshCollisionBvh::setPresent(int prop, bool present) {
    const auto placed = placedProps_.find(prop);
    if (placed == placedProps_.end()) return;
    const uint8_t flags = present ? placed->second.flags : uint8_t(0);
    if (placed->second.instance >= 0) instances_[size_t(placed->second.instance)].flags = flags;
    for (const int tri : placed->second.looseTriangles) tris_[size_t(tri)].flags = flags;
}

void MeshCollisionBvh::build() {
    nodes_.clear();
    indices_.resize(tris_.size());
    std::iota(indices_.begin(), indices_.end(), 0);
    if (!tris_.empty()) {
        nodes_.reserve(tris_.size() * 2);
        buildRange(0, int(tris_.size()));
        tris_ = arranged(tris_, indices_);
    }
    instanceNodes_.clear();
    instanceIndices_.resize(instances_.size());
    std::iota(instanceIndices_.begin(), instanceIndices_.end(), 0);
    if (!instances_.empty()) {
        instanceNodes_.reserve(instances_.size() * 2);
        buildInstanceRange(0, int(instances_.size()));
        instances_ = arranged(instances_, instanceIndices_);
    }
    columns_ = instances_.empty() ? nullptr : indexColumns(instances_, instanceVisitOrder());
    placedProps_.clear();
    for (size_t i = 0; i < instances_.size(); ++i)
        if (instances_[i].prop >= 0) placedProps_[instances_[i].prop] = {int(i), {}, instances_[i].flags};
    for (size_t i = 0; i < tris_.size(); ++i) {
        if (tris_[i].prop < 0) continue;
        PlacedProp& placed = placedProps_[tris_[i].prop];
        placed.looseTriangles.push_back(int(i));
        placed.flags = tris_[i].flags;
    }
    indices_ = {};
    instanceIndices_ = {};
    Vec3 mn{FLT_BIG, FLT_BIG, FLT_BIG}, mx{-FLT_BIG, -FLT_BIG, -FLT_BIG};
    bool any = false;
    if (!nodes_.empty()) mn = vMin(mn, nodes_[0].bmin), mx = vMax(mx, nodes_[0].bmax), any = true;
    if (!instanceNodes_.empty()) mn = vMin(mn, instanceNodes_[0].bmin), mx = vMax(mx, instanceNodes_[0].bmax), any = true;
    if (terrain_) {
        for (const TerrainLayer& l : terrain_->layers) {
            mn = vMin(mn, Vec3{l.x0, terrain_->minY, l.z0});
            mx = vMax(mx, Vec3{l.x1(), terrain_->maxY, l.z1()});
            any = true;
        }
    }
    bmin_ = any ? mn : Vec3{};
    bmax_ = any ? mx : Vec3{};
}

int MeshCollisionBvh::buildRange(int begin, int end) {
    const int nodeIdx = int(nodes_.size());
    nodes_.push_back({});
    Vec3 mn{FLT_BIG, FLT_BIG, FLT_BIG};
    Vec3 mx{-FLT_BIG, -FLT_BIG, -FLT_BIG};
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
        const float mnAxis = axis == 0 ? t.bmin.x : axis == 1 ? t.bmin.y : t.bmin.z;
        const float mxAxis = axis == 0 ? t.bmax.x : axis == 1 ? t.bmax.y : t.bmax.z;
        return (mnAxis + mxAxis) * 0.5f;
    };
    std::nth_element(indices_.begin() + begin, indices_.begin() + mid, indices_.begin() + end,
                     [&](int a, int b) { return axisCenter(a) < axisCenter(b); });

    const int left = buildRange(begin, mid);
    const int right = buildRange(mid, end);
    nodes_[size_t(nodeIdx)].left = left;
    nodes_[size_t(nodeIdx)].right = right;
    return nodeIdx;
}

int MeshCollisionBvh::buildInstanceRange(int begin, int end) {
    const int nodeIdx = int(instanceNodes_.size());
    instanceNodes_.push_back({});
    Vec3 mn{FLT_BIG, FLT_BIG, FLT_BIG}, mx{-FLT_BIG, -FLT_BIG, -FLT_BIG};
    for (int i = begin; i < end; ++i) {
        const CollisionInstance& in = instances_[size_t(instanceIndices_[size_t(i)])];
        mn = vMin(mn, in.bmin);
        mx = vMax(mx, in.bmax);
    }
    instanceNodes_[size_t(nodeIdx)].bmin = mn;
    instanceNodes_[size_t(nodeIdx)].bmax = mx;
    const int n = end - begin;
    if (n <= 4) {
        instanceNodes_[size_t(nodeIdx)].first = begin;
        instanceNodes_[size_t(nodeIdx)].count = n;
        return nodeIdx;
    }
    const Vec3 ext = mx - mn;
    const int axis = ext.z > ext.x ? 2 : 0;
    const int mid = begin + n / 2;
    auto centre = [&](int idx) {
        const CollisionInstance& in = instances_[size_t(idx)];
        return axis == 0 ? in.bmin.x + in.bmax.x : in.bmin.z + in.bmax.z;
    };
    std::nth_element(instanceIndices_.begin() + begin, instanceIndices_.begin() + mid, instanceIndices_.begin() + end,
                     [&](int a, int b) { return centre(a) < centre(b); });
    const int left = buildInstanceRange(begin, mid);
    const int right = buildInstanceRange(mid, end);
    instanceNodes_[size_t(nodeIdx)].left = left;
    instanceNodes_[size_t(nodeIdx)].right = right;
    return nodeIdx;
}

std::vector<int> MeshCollisionBvh::instanceVisitOrder() const {
    std::vector<int> order;
    order.reserve(instances_.size());
    walkBoxes(instanceNodes_, [](Vec3, Vec3) { return true; }, [&](int k) { order.push_back(k); });
    return order;
}

std::shared_ptr<const MeshCollisionBvh::ColumnIndex> MeshCollisionBvh::indexColumns(const std::vector<CollisionInstance>& instances,
                                                                                    const std::vector<int>& order) {
    auto index = std::make_shared<ColumnIndex>();
    Vec3 lo{FLT_BIG, FLT_BIG, FLT_BIG}, hi{-FLT_BIG, -FLT_BIG, -FLT_BIG};
    for (const CollisionInstance& in : instances) lo = vMin(lo, in.bmin), hi = vMax(hi, in.bmax);
    index->x0 = lo.x - COLUMN_MARGIN, index->z0 = lo.z - COLUMN_MARGIN;
    index->cols = int((hi.x + COLUMN_MARGIN - index->x0) / COLUMN_SIZE) + 1;
    index->rows = int((hi.z + COLUMN_MARGIN - index->z0) / COLUMN_SIZE) + 1;
    const auto forEachColumn = [&](const CollisionInstance& in, auto visit) {
        const int i0 = std::max(0, int((in.bmin.x - COLUMN_MARGIN - index->x0) / COLUMN_SIZE));
        const int j0 = std::max(0, int((in.bmin.z - COLUMN_MARGIN - index->z0) / COLUMN_SIZE));
        const int i1 = std::min(index->cols - 1, int((in.bmax.x + COLUMN_MARGIN - index->x0) / COLUMN_SIZE));
        const int j1 = std::min(index->rows - 1, int((in.bmax.z + COLUMN_MARGIN - index->z0) / COLUMN_SIZE));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) visit(size_t(j) * size_t(index->cols) + size_t(i));
    };
    index->first.assign(size_t(index->cols) * size_t(index->rows) + 1, 0);
    for (const CollisionInstance& in : instances) forEachColumn(in, [&](size_t column) { ++index->first[column + 1]; });
    std::partial_sum(index->first.begin(), index->first.end(), index->first.begin());
    index->entries.resize(index->first.back());
    std::vector<uint32_t> next(index->first.begin(), index->first.end() - 1);
    for (const int k : order) {
        const CollisionInstance& in = instances[size_t(k)];
        forEachColumn(in, [&](size_t column) { index->entries[next[column]++] = {in.bmin.y, in.bmax.y, k}; });
    }
    return index;
}

std::pair<const MeshCollisionBvh::ColumnEntry*, const MeshCollisionBvh::ColumnEntry*> MeshCollisionBvh::ColumnIndex::around(float x, float z) const {
    const float i = std::floor((x - x0) / COLUMN_SIZE), j = std::floor((z - z0) / COLUMN_SIZE);
    if (!(i >= 0 && j >= 0 && i < float(cols) && j < float(rows))) return {nullptr, nullptr};
    const size_t column = size_t(j) * size_t(cols) + size_t(i);
    return {entries.data() + first[column], entries.data() + first[column + 1]};
}

/** Whether the column of `start` still holds everything within `radius` of `now`. */
bool MeshCollisionBvh::ColumnIndex::covers(Vec2 start, Vec2 now, float radius) const {
    const float left = x0 + std::floor((start.x - x0) / COLUMN_SIZE) * COLUMN_SIZE, near = z0 + std::floor((start.y - z0) / COLUMN_SIZE) * COLUMN_SIZE;
    const float spare = COLUMN_MARGIN - radius - COLUMN_ROUNDING;
    return now.x >= left - spare && now.x <= left + COLUMN_SIZE + spare && now.y >= near - spare && now.y <= near + COLUMN_SIZE + spare;
}

bool MeshCollisionBvh::fallen(const CollisionInstance& in) const {
    if (razed_.empty() || in.building < 0) return false;
    return std::any_of(razed_.begin(), razed_.end(), [&](const RazedBuilding& r) { return r.building == in.building && (in.bmin.y + in.bmax.y) * 0.5f > r.height; });
}

const RazedBuilding* MeshCollisionBvh::ruinOf(const CollisionInstance& in) const {
    if (razed_.empty() || in.building < 0) return nullptr;
    const auto razed = std::find_if(razed_.begin(), razed_.end(), [&](const RazedBuilding& r) { return r.building == in.building; });
    return razed == razed_.end() ? nullptr : &*razed;
}

float MeshCollisionBvh::floorLimit(const CollisionInstance& in, float ceilY) const {
    const RazedBuilding* ruin = ruinOf(in);
    return ruin ? std::min(ceilY, ruin->height + RUIN_FLOOR_ABOVE_CUT) : ceilY;
}

bool MeshCollisionBvh::brokenOffBelow(const CollisionInstance& in, float y) const {
    const RazedBuilding* ruin = ruinOf(in);
    return ruin && y >= ruin->height;
}

bool MeshCollisionBvh::groundLocal(float x, float z, float ceilY, uint8_t mask, float& bestY, Vec3& bestN) const {
    bool hit = false;
    walkBoxes(
        nodes_,
        [&](Vec3 mn, Vec3 mx) {
            return !(x < mn.x - GROUND_BOX_PAD || x > mx.x + GROUND_BOX_PAD || z < mn.z - GROUND_BOX_PAD || z > mx.z + GROUND_BOX_PAD ||
                     mn.y > ceilY || mx.y < bestY);
        },
        [&](int k) {
            const CollisionTri& t = tris_[size_t(k)];
            if ((t.flags & mask) == 0) return;
            if (x < t.bmin.x - GROUND_BOX_PAD || x > t.bmax.x + GROUND_BOX_PAD || z < t.bmin.z - GROUND_BOX_PAD ||
                z > t.bmax.z + GROUND_BOX_PAD)
                return;
            hit |= groundTri(t.a, t.b, t.c, t.normal, x, z, ceilY, bestY, bestN);
        });
    return hit;
}

void MeshCollisionBvh::materialLocal(Vec3 feet, float ceilY, float& bestY, uint8_t& material) const {
    walkBoxes(
        nodes_,
        [&](Vec3 low, Vec3 high) {
            return feet.x >= low.x - GROUND_BOX_PAD && feet.x <= high.x + GROUND_BOX_PAD && feet.z >= low.z - GROUND_BOX_PAD &&
                   feet.z <= high.z + GROUND_BOX_PAD && low.y <= ceilY && high.y >= bestY;
        },
        [&](int k) {
            const CollisionTri& t = tris_[size_t(k)];
            Vec3 normal;
            if (t.material != UNKNOWN_MATERIAL && groundTri(t.a, t.b, t.c, t.normal, feet.x, feet.z, ceilY, bestY, normal)) material = t.material;
        });
}

void MeshCollisionBvh::terrainMaterial(Vec3 feet, float ceilY, float& bestY, uint8_t& material) const {
    const TerrainLayer* layer = terrain_ ? terrain_->layerAt(feet.x, feet.z) : nullptr;
    float y = 0;
    if (!layer || !terrain_->height(feet.x, feet.z, y) || y > ceilY || y <= bestY) return;
    const int i = std::clamp(int((feet.x - layer->x0) / layer->cell), 0, layer->cols - 2);
    const int j = std::clamp(int((feet.z - layer->z0) / layer->cell), 0, layer->rows - 2);
    const size_t index = layer->material(i, j);
    if (index >= terrainMaterials_.size() || terrainMaterials_[index] == UNKNOWN_MATERIAL) return;
    bestY = y;
    material = terrainMaterials_[index];
}

uint8_t MeshCollisionBvh::floorMaterial(Vec3 feet, float reach) const {
    const float ceilY = feet.y + reach;
    float bestY = feet.y - reach;
    uint8_t material = UNKNOWN_MATERIAL;
    materialLocal(feet, ceilY, bestY, material);
    const auto [begin, end] = columns_ ? columns_->around(feet.x, feet.z) : std::pair<const ColumnEntry*, const ColumnEntry*>{};
    for (const ColumnEntry* entry = begin; entry != end; ++entry) {
        if (entry->bottom > ceilY || entry->top < bestY) continue;
        const CollisionInstance& in = instances_[size_t(entry->instance)];
        if ((in.flags & COL_WALKABLE) == 0) continue;
        const Vec3 local = in.inverse.transformPoint(feet);
        float localBest = in.inverse.transformPoint({feet.x, bestY, feet.z}).y;
        uint8_t found = UNKNOWN_MATERIAL;
        in.shape->materialLocal(local, in.inverse.transformPoint({feet.x, floorLimit(in, ceilY), feet.z}).y, localBest, found);
        if (found == UNKNOWN_MATERIAL) continue;
        bestY = in.xform.transformPoint({local.x, localBest, local.z}).y;
        material = found;
    }
    terrainMaterial(feet, ceilY, bestY, material);
    return material;
}

float MeshCollisionBvh::terrainHeight(float x, float z, float fallback) const {
    float height = 0;
    return terrain_ && terrain_->height(x, z, height, nullptr) ? height : fallback;
}

bool MeshCollisionBvh::groundHeight(float x, float z, float refY, float maxStepUp, float& outY, Vec3* outNormal) const {
    if (empty()) return false;
    const float ceilY = refY > -1e8f ? refY + maxStepUp : bmax_.y + 10.0f;
    auto sample = [&](float sx, float sz, float& bestY, Vec3& bestN) {
        bestY = -FLT_BIG;
        bestN = {0, 1, 0};
        bool hit = groundLocal(sx, sz, ceilY, COL_WALKABLE, bestY, bestN);
        const auto [begin, end] = columns_ ? columns_->around(sx, sz) : std::pair<const ColumnEntry*, const ColumnEntry*>{};
        for (const ColumnEntry* entry = begin; entry != end; ++entry) {
            if (entry->bottom > ceilY || entry->top < bestY) continue;
            const CollisionInstance& in = instances_[size_t(entry->instance)];
            if (sx < in.bmin.x - GROUND_BOX_PAD || sx > in.bmax.x + GROUND_BOX_PAD || sz < in.bmin.z - GROUND_BOX_PAD || sz > in.bmax.z + GROUND_BOX_PAD)
                continue;
            if ((in.flags & COL_WALKABLE) == 0) continue;
            const float limit = floorLimit(in, ceilY);
            if (in.bmin.y > limit) continue;
            const Vec3 lc = in.inverse.transformPoint({sx, limit, sz});
            float ly = bestY > -1e30f ? in.inverse.transformPoint({sx, bestY, sz}).y : -FLT_BIG;
            Vec3 ln{0, 1, 0};
            if (!in.shape->groundLocal(lc.x, lc.z, lc.y, COL_WALKABLE, ly, ln)) continue;
            bestY = in.xform.transformPoint({lc.x, ly, lc.z}).y;
            bestN = instanceNormal(in, ln);
            hit = true;
        }
        if (terrain_) {
            float ty = 0.0f;
            Vec3 tn{0, 1, 0};
            if (terrain_->height(sx, sz, ty, &tn) && tn.y >= WALKABLE_NY && ty <= ceilY && ty > bestY) {
                bestY = ty;
                bestN = tn;
                hit = true;
            }
        }
        return hit;
    };
    float bestY = -FLT_BIG;
    Vec3 bestN{0, 1, 0};
    bool hit = sample(x, z, bestY, bestN);
    if (!hit) {
        constexpr float EPS = 0.03f;
        const float ox[4] = {EPS, -EPS, 0.0f, 0.0f};
        const float oz[4] = {0.0f, 0.0f, EPS, -EPS};
        for (int k = 0; k < 4 && !hit; ++k) hit = sample(x + ox[k], z + oz[k], bestY, bestN);
    }
    if (float overlayY = 0; overlay_) {
        Vec3 overlayN{0, 1, 0};
        if (overlay_->groundHeight(x, z, refY, maxStepUp, overlayY, &overlayN) && (!hit || overlayY > bestY)) {
            bestY = overlayY;
            bestN = overlayN;
            hit = true;
        }
    }
    if (hit) {
        outY = bestY;
        if (outNormal) *outNormal = bestN;
    }
    return hit;
}

bool MeshCollisionBvh::supportHeight(float x, float z, float refY, float maxStepUp, float footRadius, float& outY, Vec3* outNormal) const {
    float centerY = 0.0f;
    Vec3 centerN{0, 1, 0};
    const bool centerHit = groundHeight(x, z, refY, maxStepUp, centerY, &centerN);
    if (centerHit && (refY <= -1e8f || centerY >= refY - SUPPORT_DROP_THRESHOLD)) {
        outY = centerY;
        if (outNormal) *outNormal = centerN;
        return true;
    }
    if (footRadius <= 1e-4f) {
        if (!centerHit) return false;
        outY = centerY;
        if (outNormal) *outNormal = centerN;
        return true;
    }
    const float offsets[4][2] = {{footRadius, 0.0f}, {-footRadius, 0.0f}, {0.0f, footRadius}, {0.0f, -footRadius}};
    bool bestHit = centerHit;
    float bestY = centerHit ? centerY : -FLT_BIG;
    Vec3 bestN = centerN;
    bool bridged = false;
    for (const auto& off : offsets) {
        float hy = 0.0f;
        Vec3 hn{0, 1, 0};
        if (!groundHeight(x + off[0], z + off[1], refY, maxStepUp, hy, &hn)) continue;
        const bool keepsLevel = refY <= -1e8f || hy >= refY - SUPPORT_DROP_THRESHOLD;
        if (keepsLevel && (!bridged || hy > bestY)) {
            bestY = hy;
            bestN = hn;
            bestHit = true;
            bridged = true;
        } else if (!bridged && (!bestHit || hy > bestY)) {
            bestY = hy;
            bestN = hn;
            bestHit = true;
        }
    }
    if (!bestHit) return false;
    outY = bestY;
    if (outNormal) *outNormal = bestN;
    return true;
}

bool MeshCollisionBvh::pushLocal(Vec3& p, float radius, float yMin, float yMax, uint8_t mask) const {
    bool moved = false;
    walkBoxes(
        nodes_,
        [&](Vec3 mn, Vec3 mx) {
            return !(p.x + radius < mn.x || p.x - radius > mx.x || p.z + radius < mn.z || p.z - radius > mx.z || yMax < mn.y || yMin > mx.y);
        },
        [&](int k) {
            const CollisionTri& t = tris_[size_t(k)];
            if ((t.flags & mask) == 0) return;
            moved |= pushTri(p, t.a, t.b, t.c, t.normal, t.bmin, t.bmax, radius, yMin, yMax);
        });
    return moved;
}

bool MeshCollisionBvh::pushOutOfInstance(const CollisionInstance& in, Vec3& p, float radius, float yMin, float yMax) const {
    if ((in.flags & COL_SOLID) == 0 || fallen(in) || brokenOffBelow(in, yMin)) return false;
    if (p.x + radius < in.bmin.x || p.x - radius > in.bmax.x || p.z + radius < in.bmin.z || p.z - radius > in.bmax.z) return false;
    if (yMax < in.bmin.y || yMin > in.bmax.y) return false;
    Vec3 lp = in.inverse.transformPoint(p);
    const float ly0 = in.inverse.transformPoint({p.x, yMin, p.z}).y, ly1 = in.inverse.transformPoint({p.x, yMax, p.z}).y;
    if (!in.shape->pushLocal(lp, radius / in.scaleXZ, ly0, ly1, COL_SOLID)) return false;
    const Vec3 w = in.xform.transformPoint(lp);
    p.x = w.x, p.z = w.z;
    return true;
}

/** False if the body was pushed so far that the column no longer knows everything around it. */
bool MeshCollisionBvh::pushOutOfColumn(Vec3& p, float radius, float yMin, float yMax, bool& moved) const {
    const Vec2 start{p.x, p.z};
    if (!columns_->covers(start, start, radius)) return false;
    const auto [begin, end] = columns_->around(p.x, p.z);
    for (const ColumnEntry* entry = begin; entry != end; ++entry) {
        if (yMax < entry->bottom || yMin > entry->top) continue;
        if (!pushOutOfInstance(instances_[size_t(entry->instance)], p, radius, yMin, yMax)) continue;
        moved = true;
        if (!columns_->covers(start, {p.x, p.z}, radius)) return false;
    }
    return true;
}

bool MeshCollisionBvh::pushOutOfInstances(Vec3& p, float radius, float yMin, float yMax) const {
    if (!columns_) return false;
    const Vec3 start = p;
    bool moved = false;
    if (pushOutOfColumn(p, radius, yMin, yMax, moved)) return moved;
    p = start;
    moved = false;
    walkBoxes(
        instanceNodes_,
        [&](Vec3 mn, Vec3 mx) {
            return !(p.x + radius < mn.x || p.x - radius > mx.x || p.z + radius < mn.z || p.z - radius > mx.z || yMax < mn.y || yMin > mx.y);
        },
        [&](int k) { moved |= pushOutOfInstance(instances_[size_t(k)], p, radius, yMin, yMax); });
    return moved;
}

Vec3 MeshCollisionBvh::resolveCapsule(Vec3 feetPos, float radius, float height) const {
    if (empty()) return feetPos;
    Vec3 p = feetPos;
    const float stepClearance = std::min(CAPSULE_STEP_CLEARANCE, height * 0.4f);
    const float yMin = p.y + stepClearance;
    const float yMax = p.y + std::max(stepClearance + 0.1f, height - 0.1f);
    for (int iter = 0; iter < 6; ++iter) {
        bool moved = pushLocal(p, radius, yMin, yMax, COL_SOLID);
        moved |= pushOutOfInstances(p, radius, yMin, yMax);
        if (terrain_) {
            const TerrainLayer* l = terrain_->layerAt(p.x, p.z);
            if (l) {
                const int i0 = std::max(0, int(std::floor((p.x - radius - l->x0) / l->cell)));
                const int i1 = std::min(l->cols - 2, int(std::floor((p.x + radius - l->x0) / l->cell)));
                const int j0 = std::max(0, int(std::floor((p.z - radius - l->z0) / l->cell)));
                const int j1 = std::min(l->rows - 2, int(std::floor((p.z + radius - l->z0) / l->cell)));
                Vec3 v[6];
                for (int j = j0; j <= j1; ++j)
                    for (int i = i0; i <= i1; ++i) {
                        if (l->material(i, j) == 255) continue;
                        l->cellTriangles(i, j, v);
                        for (int t = 0; t < 6; t += 3) {
                            const Vec3 n = triNormal(v[t], v[t + 1], v[t + 2]);
                            moved |= pushTri(p, v[t], v[t + 1], v[t + 2], n, vMin(v[t], vMin(v[t + 1], v[t + 2])),
                                             vMax(v[t], vMax(v[t + 1], v[t + 2])), radius, yMin, yMax);
                        }
                    }
            }
        }
        if (!moved) break;
    }
    return overlay_ ? overlay_->resolveCapsule(p, radius, height) : p;
}

bool MeshCollisionBvh::rayLocal(Vec3 origin, Vec3 dir, uint8_t mask, float& bestT, Vec3& bestN, uint8_t& material) const {
    const Vec3 invDir{
        std::abs(dir.x) > 1e-8f ? 1.0f / dir.x : 1e8f,
        std::abs(dir.y) > 1e-8f ? 1.0f / dir.y : 1e8f,
        std::abs(dir.z) > 1e-8f ? 1.0f / dir.z : 1e8f,
    };
    bool hit = false;
    walkBoxes(
        nodes_, [&](Vec3 mn, Vec3 mx) { return rayBox(origin, invDir, mn, mx, bestT); },
        [&](int k) {
            const CollisionTri& t = tris_[size_t(k)];
            if ((t.flags & mask) == 0) return;
            float tt = 0.0f;
            if (rayTriangle(origin, dir, t.a, t.b, t.c, tt) && tt < bestT) {
                bestT = tt;
                bestN = t.normal;
                material = t.material;
                hit = true;
            }
        });
    return hit;
}

bool MeshCollisionBvh::raycast(Vec3 origin, Vec3 dir, float maxDist, float& outT, Vec3* outNormal, uint8_t* outMaterial) const {
    if (empty()) return false;
    float bestT = maxDist;
    uint8_t material = UNKNOWN_MATERIAL;
    Vec3 bestN{0, 1, 0};
    bool hit = rayLocal(origin, dir, COL_SOLID, bestT, bestN, material);
    const Vec3 invDir{
        std::abs(dir.x) > 1e-8f ? 1.0f / dir.x : 1e8f,
        std::abs(dir.y) > 1e-8f ? 1.0f / dir.y : 1e8f,
        std::abs(dir.z) > 1e-8f ? 1.0f / dir.z : 1e8f,
    };
    walkBoxes(
        instanceNodes_, [&](Vec3 mn, Vec3 mx) { return rayBox(origin, invDir, mn, mx, bestT); },
        [&](int k) {
            const CollisionInstance& in = instances_[size_t(k)];
            if ((in.flags & COL_SOLID) == 0 || fallen(in) || !rayBox(origin, invDir, in.bmin, in.bmax, bestT)) return;
            Vec3 ln{0, 1, 0};
            float reached = bestT;
            uint8_t struck = UNKNOWN_MATERIAL;
            if (!in.shape->rayLocal(in.inverse.transformPoint(origin), in.inverse.transformDir(dir), COL_SOLID, reached, ln, struck)) return;
            if (brokenOffBelow(in, origin.y + dir.y * reached)) return;
            bestT = reached;
            bestN = instanceNormal(in, ln);
            material = struck;
            hit = true;
        });
    if (terrain_) {
        const float len = std::sqrt(dot(dir, dir));
        if (len > 1e-8f) {
            float prevS = 0.0f;
            bool havePrev = false;
            float t = 0.0f;
            while (t <= bestT) {
                const Vec3 q = origin + dir * t;
                const TerrainLayer* l = terrain_->layerAt(q.x, q.z);
                const float stepM = l ? std::max(0.5f, l->cell * 0.5f) : 4.0f;
                if (l) {
                    const float s = q.y - l->height(q.x, q.z);
                    if (std::abs(s) < 1.5f + stepM || (havePrev && (s < 0.0f) != (prevS < 0.0f))) {
                        const int ci = int(std::floor((q.x - l->x0) / l->cell)), cj = int(std::floor((q.z - l->z0) / l->cell));
                        Vec3 v[6];
                        for (int j = std::max(0, cj - 1); j <= std::min(l->rows - 2, cj + 1); ++j)
                            for (int i = std::max(0, ci - 1); i <= std::min(l->cols - 2, ci + 1); ++i) {
                                if (l->material(i, j) == 255) continue;
                                l->cellTriangles(i, j, v);
                                for (int tr = 0; tr < 6; tr += 3) {
                                    float tt = 0.0f;
                                    if (rayTriangle(origin, dir, v[tr], v[tr + 1], v[tr + 2], tt) && tt < bestT) {
                                        bestT = tt;
                                        bestN = triNormal(v[tr], v[tr + 1], v[tr + 2]);
                                        material = l->material(i, j) < terrainMaterials_.size() ? terrainMaterials_[l->material(i, j)] : UNKNOWN_MATERIAL;
                                        hit = true;
                                    }
                                }
                            }
                    }
                    prevS = s;
                    havePrev = true;
                } else {
                    havePrev = false;
                }
                if (q.y > terrain_->maxY + 2.0f && dir.y >= 0.0f) break;
                t += stepM / len;
            }
        }
    }
    if (overlay_) hit |= overlay_->raycast(origin, dir, bestT, bestT, &bestN, &material);
    if (hit) {
        outT = bestT;
        if (outNormal) *outNormal = bestN;
        if (outMaterial) *outMaterial = material;
    }
    return hit;
}

}
