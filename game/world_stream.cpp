#include "game/world_stream.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <unordered_map>

namespace game {

using namespace mm;

namespace {

constexpr float TILE = 128.0f;
constexpr float BUCKET = 64.0f;
constexpr float SKIRT = 4.0f;

Vec3 layerNormal(const TerrainLayer& l, int i, int j) {
    const int i0 = std::max(i - 1, 0), i1 = std::min(i + 1, l.cols - 1);
    const int j0 = std::max(j - 1, 0), j1 = std::min(j + 1, l.rows - 1);
    const float dx = (l.at(i1, j) - l.at(i0, j)) / (l.cell * float(std::max(i1 - i0, 1)));
    const float dz = (l.at(i, j1) - l.at(i, j0)) / (l.cell * float(std::max(j1 - j0, 1)));
    return normalize(Vec3{-dx, 1.0f, -dz});
}

float distanceToBox(Vec3 p, Vec3 lo, Vec3 hi) {
    const float dx = std::max({lo.x - p.x, 0.0f, p.x - hi.x});
    const float dy = std::max({lo.y - p.y, 0.0f, p.y - hi.y});
    const float dz = std::max({lo.z - p.z, 0.0f, p.z - hi.z});
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

void setColour(MeshVertex& v, Vec4 c) {
    auto b = [](float f) { return uint8_t(std::lround(std::clamp(f, 0.0f, 1.0f) * 255.0f)); };
    v.r = b(c.x), v.g = b(c.y), v.b = b(c.z), v.a = b(c.w);
}

constexpr float FADE_BAND_SHARE = 0.1f;

float maxScale(Vec3 s) { return std::max({std::abs(s.x), std::abs(s.y), std::abs(s.z)}); }

}  // namespace

void WorldStream::clear() {
    draws_.clear();
    buckets_.clear();
    tiles_.clear();
    propItems_ = terrainItems_ = 0;
}

namespace {
constexpr float WALL_PROJECTION_SLOPE = 0.72f;

Vec2 groundTexturePoint(Vec3 p, float repeat) { return {p.x / repeat, p.z / repeat}; }

Vec2 wallTexturePoint(Vec3 p, Vec3 faceNormal, float repeat) {
    const float along = std::abs(faceNormal.x) > std::abs(faceNormal.z) ? p.z : p.x;
    return {along / repeat, -p.y / repeat};
}
}  // namespace

void WorldStream::buildTerrain(const TerrainGrid& grid, const AuthoredTerrain& desc, const UploadedGlb* palette, MeshPool& pool,
                               std::vector<PendingTerrain>& pending) {
    struct Block {
        int i, j, ie, je;
        uint8_t mat;
    };
    for (size_t li = 0; li < grid.layers.size(); ++li) {
        const TerrainLayer& l = grid.layers[li];
        const int per = std::max(1, int(std::lround(TILE / l.cell)));
        const int coarseStep = std::max(1, int(std::lround(4.0f / l.cell)));
        for (int tj = 0; tj * per < l.rows - 1; ++tj)
            for (int ti = 0; ti * per < l.cols - 1; ++ti) {
                const int i0 = ti * per, j0 = tj * per, i1 = std::min(i0 + per, l.cols - 1), j1 = std::min(j0 + per, l.rows - 1);
                Tile tile;
                float lo = std::numeric_limits<float>::max(), hi = -lo;
                for (int j = j0; j <= j1; ++j)
                    for (int i = i0; i <= i1; ++i) lo = std::min(lo, l.at(i, j)), hi = std::max(hi, l.at(i, j));
                tile.bmin = {l.x0 + l.cell * float(i0), lo - SKIRT * 2.0f, l.z0 + l.cell * float(j0)};
                tile.bmax = {l.x0 + l.cell * float(i1), hi, l.z0 + l.cell * float(j1)};
                const size_t tileIndex = tiles_.size();
                bool any = false;
                for (int lod = 0; lod < 2; ++lod) {
                    const int s = lod == 0 ? 1 : coarseStep;
                    const float skirt = SKIRT * float(lod + 1);
                    std::vector<Block> blocks;
                    for (int bj = j0; bj < j1; bj += s)
                        for (int bi = i0; bi < i1; bi += s) {
                            const int ie = std::min(bi + s, i1), je = std::min(bj + s, j1);
                            const uint8_t m = l.material(bi, bj);
                            if (m == 255 || l.material(ie - 1, je - 1) == 255) continue;
                            if (grid.coveredByFiner(li, bi, bj) && grid.coveredByFiner(li, ie - 1, je - 1)) continue;
                            blocks.push_back({bi, bj, ie, je, m});
                        }
                    std::vector<uint8_t> mats;
                    for (const Block& b : blocks)
                        if (std::find(mats.begin(), mats.end(), b.mat) == mats.end()) mats.push_back(b.mat);
                    std::sort(mats.begin(), mats.end());
                    const int stride = i1 - i0 + 1;
                    std::vector<int32_t> slot(size_t(stride) * size_t(j1 - j0 + 1));
                    for (uint8_t mat : mats) {
                        const float repeat = mat < desc.tiles.size() && desc.tiles[mat] > 0.0f ? desc.tiles[mat] : 4.0f;
                        Vec4 colour{1, 1, 1, 1};
                        if (palette && !palette->parts.empty())
                            colour = palette->parts[std::min<size_t>(mat, palette->parts.size() - 1)].material.baseColor;
                        MeshData md;
                        std::fill(slot.begin(), slot.end(), -1);
                        auto makeTextured = [&](Vec3 p, Vec3 n, Vec2 texturePoint) {
                            const uint32_t k = md.vertex(p, n, texturePoint.x, texturePoint.y);
                            setColour(md.vertices[k], colour);
                            return k;
                        };
                        auto make = [&](Vec3 p, Vec3 n) { return makeTextured(p, n, groundTexturePoint(p, repeat)); };
                        auto vert = [&](int i, int j) {
                            int32_t& k = slot[size_t(j - j0) * size_t(stride) + size_t(i - i0)];
                            if (k < 0) k = int32_t(make(l.vertex(i, j), layerNormal(l, i, j)));
                            return uint32_t(k);
                        };
                        auto curtain = [&](int ia, int ja, int ib, int jb, Vec3 outward) {
                            const Vec3 pa = l.vertex(ia, ja), pb = l.vertex(ib, jb);
                            const Vec3 na = layerNormal(l, ia, ja), nb = layerNormal(l, ib, jb);
                            const uint32_t a = make(pa, na), b = make(pb, nb);
                            const uint32_t c = make(pb - Vec3{0, skirt, 0}, nb), d = make(pa - Vec3{0, skirt, 0}, na);
                            const Vec3 face = cross(pb - pa, Vec3{0, -skirt, 0});
                            if (dot(face, outward) >= 0.0f) md.quad(a, b, c, d);
                            else md.quad(a, d, c, b);
                        };
                        for (const Block& b : blocks) {
                            if (b.mat != mat) continue;
                            const Vec3 faceNormal = normalize(cross(l.vertex(b.i, b.je) - l.vertex(b.ie, b.j), l.vertex(b.ie, b.je) - l.vertex(b.i, b.j)));
                            const bool steep = std::abs(faceNormal.y) < WALL_PROJECTION_SLOPE;
                            auto corner = [&](int i, int j) {
                                if (!steep) return vert(i, j);
                                const Vec3 p = l.vertex(i, j);
                                return makeTextured(p, layerNormal(l, i, j), wallTexturePoint(p, faceNormal, repeat));
                            };
                            const uint32_t va = corner(b.i, b.j), vb = corner(b.ie, b.j), vc = corner(b.ie, b.je), vd = corner(b.i, b.je);
                            md.tri(va, vd, vc);
                            md.tri(va, vc, vb);
                            if (b.i == i0) curtain(b.i, b.j, b.i, b.je, {-1, 0, 0});
                            if (b.ie == i1) curtain(b.ie, b.j, b.ie, b.je, {1, 0, 0});
                            if (b.j == j0) curtain(b.i, b.j, b.ie, b.j, {0, 0, -1});
                            if (b.je == j1) curtain(b.i, b.je, b.ie, b.je, {0, 0, 1});
                        }
                        if (md.indices.empty()) continue;
                        md.computeTangents();
                        pending.push_back({pool.add(md), mat, tileIndex, lod});
                        any = true;
                    }
                }
                if (any) tiles_.push_back(tile);
            }
    }
}

void WorldStream::load(const AuthoredScene& scene, const TerrainGrid* terrain, MeshPool& pool, PbrAssetBank& bank, Renderer& renderer) {
    const auto t0 = std::chrono::steady_clock::now();
    if (!marked_) {
        poolMark_ = pool.mark();
        bankMark_ = bank.glbCount();
        marked_ = true;
    }
    clear();
    pool.truncate(poolMark_);
    bank.forgetSince(bankMark_);

    std::vector<std::string> glbs;
    {
        std::unordered_map<std::string, bool> seen;
        for (const AuthoredProp& p : scene.props)
            if (p.visible && seen.emplace(p.glb, true).second) glbs.push_back(p.glb);
    }
    for (const std::string& g : glbs) bank.preloadGlb(g, pool);
    const UploadedGlb* palette = scene.terrain.palette.empty() ? nullptr : bank.preloadGlb(scene.terrain.palette, pool);
    std::vector<PendingTerrain> pending;
    if (terrain && !terrain->empty() && palette) buildTerrain(*terrain, scene.terrain, palette, pool, pending);

    pool.upload();
    renderer.rebindMeshPool();
    bank.registerMaterials(renderer.pbrMaterials());

    const UploadedGlb* terrainPalette = palette ? bank.find(scene.terrain.palette) : nullptr;
    if (!terrainPalette) pending.clear();
    for (const PendingTerrain& pt : pending) {
        Item it;
        PbrDrawItem draw;
        draw.mesh = pt.mesh;
        draw.materialId = terrainPalette->parts[std::min<size_t>(pt.material, terrainPalette->parts.size() - 1)].materialId;
        it.center = pt.mesh.center;
        it.radius = pt.mesh.radius;
        draw.boundsCenter = it.center;
        draw.boundsRadius = it.radius;
        it.draw = addDraw(draw);
        it.anchor = it.center;
        tiles_[pt.tile].lod[size_t(pt.lod)].push_back(it);
        ++terrainItems_;
    }

    std::map<std::pair<int, int>, size_t> bucketOf;
    for (size_t index = 0; index < scene.props.size(); ++index) {
        const AuthoredProp& prop = scene.props[index];
        if (!prop.visible) continue;
        const UploadedGlb* g = bank.find(prop.glb);
        if (!g) continue;
        const Mat4 xf = Mat4::translate(prop.pos) * Mat4::rotate(Quat::euler(prop.rotEuler.x, prop.rotEuler.y, prop.rotEuler.z)) *
                        Mat4::scale(prop.scale);
        const std::pair<int, int> key{int(std::floor(prop.anchor.x / BUCKET)), int(std::floor(prop.anchor.z / BUCKET))};
        auto [bit, fresh] = bucketOf.emplace(key, buckets_.size());
        if (fresh) {
            Bucket b;
            b.bmin = Vec3{1, 1, 1} * std::numeric_limits<float>::max();
            b.bmax = b.bmin * -1.0f;
            buckets_.push_back(std::move(b));
        }
        Bucket& bucket = buckets_[bit->second];
        const size_t tier = std::min<size_t>(prop.lod, 4);
        for (const UploadedSubmesh& sub : g->parts) {
            if (sub.mesh.indexCount == 0) continue;
            Item it;
            PbrDrawItem draw;
            draw.mesh = sub.mesh;
            draw.materialId = sub.materialId;
            draw.model = xf;
            draw.boneBase = -2 - std::max(prop.building, -1);
            it.castsShadow = prop.castsShadow;
            it.center = xf.transformPoint(sub.mesh.center);
            it.radius = sub.mesh.radius * maxScale(prop.scale);
            draw.boundsCenter = it.center;
            draw.boundsRadius = it.radius;
            it.draw = addDraw(draw);
            it.anchor = prop.anchor;
            it.building = prop.building;
            it.storey = prop.storey;
            it.prop = int(index);
            const Vec3 r{it.radius, it.radius, it.radius};
            const Vec3 lo = it.center - r, hi = it.center + r;
            bucket.bmin = {std::min(bucket.bmin.x, lo.x), std::min(bucket.bmin.y, lo.y), std::min(bucket.bmin.z, lo.z)};
            bucket.bmax = {std::max(bucket.bmax.x, hi.x), std::max(bucket.bmax.y, hi.y), std::max(bucket.bmax.z, hi.z)};
            bucket.tiers[tier].push_back(it);
            ++propItems_;
        }
    }
    std::printf("Welt: %zu Modelle, %zu Objektteile in %zu Feldern, %zu Gelaendeteile in %zu Kacheln, Puffer %.1f MB, %.0f ms\n", glbs.size(),
                propItems_, buckets_.size(), terrainItems_, tiles_.size(), double(pool.bytes()) / (1024.0 * 1024.0),
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
}

uint32_t WorldStream::addDraw(const PbrDrawItem& draw) {
    draws_.push_back(draw);
    return uint32_t(draws_.size() - 1);
}

WorldStreamRanges WorldStreamRanges::scaled(float detail, float smallestPixels) {
    WorldStreamRanges r;
    for (float* range : {&r.exterior, &r.deco, &r.interior, &r.terrainDetail}) *range *= detail;
    r.smallestPixels = smallestPixels;
    return r;
}

uint8_t WorldStream::ruinOf(int building, size_t tier) const {
    if (ruins_.empty()) return 0;
    if (tier == LOD_SHELL) return RUIN_ANY;
    const auto found = building < 0 ? ruins_.end() : std::find(ruins_.begin(), ruins_.end(), building);
    return found == ruins_.end() ? 0 : uint8_t(found - ruins_.begin() + 1);
}

void WorldStream::update(const Camera& cam, std::vector<PbrSceneRef>& out, int focusBuilding, int focusStorey, float maxShadowDist) const {
    out.clear();
    const Vec3 eye = cam.eye;
    const Frustum& fr = cam.frustum;
    const float shadowRange = std::min(ranges.shadow, std::max(maxShadowDist, 0.0f));
    const float offscreenRange = std::min(ranges.offscreenShadow, shadowRange);
    const float pixelsAtOneMetre = 0.5f * float(cam.height) / std::tan(0.5f * cam.fovY);
    const float smallestAngle = ranges.smallestPixels / pixelsAtOneMetre;
    auto emit = [&](const Item& it, float dist, uint8_t ruin, uint8_t fade, bool mayCast) {
        if (it.radius < smallestAngle * dist) return;
        const bool inView = fr.sphereVisible(it.center, it.radius);
        const bool casts = mayCast && it.castsShadow && dist <= shadowRange;
        if (!inView && !(casts && dist < offscreenRange)) return;
        out.push_back({&draws_[it.draw], ruin, fade, casts, !inView});
    };
    for (const Tile& t : tiles_) {
        const float d = distanceToBox(eye, t.bmin, t.bmax);
        if (!fr.aabbVisible(t.bmin, t.bmax) && d > offscreenRange) continue;
        for (const Item& it : t.lod[d < ranges.terrainDetail ? 0 : 1]) emit(it, d, 0, FADE_SOLID, true);
    }
    const float reach[5] = {std::numeric_limits<float>::max(), ranges.exterior, ranges.deco, ranges.interior, std::numeric_limits<float>::max()};
    for (const Bucket& b : buckets_) {
        const float d = distanceToBox(eye, b.bmin, b.bmax);
        if (!fr.aabbVisible(b.bmin, b.bmax) && d > offscreenRange) continue;
        for (size_t tier = 0; tier < 5; ++tier) {
            if (b.tiers[tier].empty() || d > reach[tier] + BUCKET * 2.0f) continue;
            for (const Item& it : b.tiers[tier]) {
                if (focusBuilding >= 0 && it.building == focusBuilding && it.storey > focusStorey) continue;
                if (!hidden_.empty() && std::binary_search(hidden_.begin(), hidden_.end(), it.prop)) continue;
                if (!gone_.empty() && it.building >= 0 && std::binary_search(gone_.begin(), gone_.end(), it.building)) continue;
                const bool inFocus = focusBuilding >= 0 && it.building == focusBuilding;
                const float a = length(it.anchor - eye);
                uint8_t fade = FADE_SOLID;
                if (!inFocus && tier == LOD_SHELL) {
                    const float detailed = lodPresence(a, ranges.exterior, ranges.exterior * FADE_BAND_SHARE);
                    if (detailed >= 1.0f) continue;
                    fade = fadeIn(detailed);
                } else if (!inFocus && tier != LOD_ALWAYS) {
                    const float presence = lodPresence(a, reach[tier], reach[tier] * FADE_BAND_SHARE);
                    if (presence <= 0.0f) continue;
                    fade = fadeOut(presence);
                }
                emit(it, std::max(0.0f, length(it.center - eye) - it.radius), ruinOf(it.building, tier), fade, inFocus || tier != LOD_INTERIOR);
            }
        }
    }
}

}  // namespace game
