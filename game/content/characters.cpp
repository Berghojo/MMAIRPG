#include "game/content/characters.hpp"
#include "game/content/humanbeard.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <tuple>

#include "engine/core/jobs.hpp"
#include "engine/render/isosurface.hpp"
#include "engine/render/simplify.hpp"
#include "game/content/humanhair.hpp"
#include "game/content/items.hpp"
#include "game/content/sculpt.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;
using sculpt::Layer;
using sculpt::Sculptor;
using sculpt::Shape;

namespace {

SkinInfluence quantize(const std::vector<float>& w) {
    SkinInfluence out;
    int idx[4] = {0, 0, 0, 0};
    float val[4] = {0, 0, 0, 0};
    for (size_t b = 0; b < w.size(); ++b) {
        if (w[b] <= val[3]) continue;
        int j = 3;
        while (j > 0 && w[b] > val[j - 1]) {
            val[j] = val[j - 1];
            idx[j] = idx[j - 1];
            --j;
        }
        val[j] = w[b];
        idx[j] = int(b);
    }
    const float sum = val[0] + val[1] + val[2] + val[3];
    int total = 0;
    for (int j = 0; j < 4; ++j) {
        out.bone[j] = uint8_t(idx[j]);
        out.weight[j] = uint8_t(std::lround(val[j] / std::max(sum, 1e-9f) * 255.0f));
        total += out.weight[j];
    }
    out.weight[0] = uint8_t(int(out.weight[0]) + (255 - total));
    return out;
}

using LayerMeshes = std::array<MeshData, CharacterModel::LODS>;

/** Distance to the union of all layers except `skip`, for occlusion and hidden-surface tests. */
float fieldAt(const std::vector<Layer>& layers, Vec3 p, const Layer* skip, bool proxies) {
    float d = 1e9f;
    for (const Layer& o : layers) {
        if (&o == skip || (o.proxy && !proxies)) continue;
        const Vec3 q{std::max({o.lo.x - p.x, 0.0f, p.x - o.hi.x}), std::max({o.lo.y - p.y, 0.0f, p.y - o.hi.y}),
                     std::max({o.lo.z - p.z, 0.0f, p.z - o.hi.z})};
        if (length(q) > d) continue;
        d = std::min(d, o.eval(p, 0));
    }
    return d;
}

/** The MakeHuman meshes of a human: occlusion from the sculpted layers (clothes, hair), skin hidden under
 * them and limbs replaced by prosthetics are dropped. Underwear and equipment sit only a few millimetres over the
 * skin, so skin counts as covered by them from 1.5 mm on (no skin pokes through the thin base layer). */
MeshData fitMakeHumanMesh(const Sculptor& S, const MeshData& src) {
    const HumanoidRig& r = S.r;
    std::vector<uint8_t> hidden(src.vertices.size());
    MeshData md = src;
    for (size_t i = 0; i < md.vertices.size(); ++i) {
        MeshVertex& v = md.vertices[i];
        const Vec3 p{v.px, v.py, v.pz};
        const float nx = float(int32_t(v.normal << 22) >> 22) / 511.0f, ny = float(int32_t(v.normal << 12) >> 22) / 511.0f,
                    nz = float(int32_t(v.normal << 2) >> 22) / 511.0f;
        const Vec3 n = normalize(Vec3{nx, ny, nz});
        float occ = 0;
        for (float hh : {0.012f, 0.025f, 0.05f, 0.1f}) occ += std::clamp((hh - fieldAt(S.layers, p + n * hh, nullptr, true)) / hh, 0.0f, 1.0f);
        v.ao = uint8_t(std::lround(255.0f * (1.0f - 0.85f * occ / 4.0f)));
        hidden[i] = fieldAt(S.layers, p, nullptr, false) < -0.004f;
        if (!hidden[i])
            for (const Layer& L : S.layers)
                if (L.equip >= 0 && !L.proxy && p.x >= L.lo.x && p.x <= L.hi.x && p.y >= L.lo.y && p.y <= L.hi.y && p.z >= L.lo.z &&
                    p.z <= L.hi.z && L.eval(p, 0) < -0.0015f) {
                    hidden[i] = 1;
                    break;
                }
        // prosthetic limbs: the flesh below the socket goes
        const SkinInfluence& sk = src.skin[i];
        for (int s = 0; s < 2; ++s) {
            const int b = sk.bone[0];
            if (S.mechArm[s] && (b == r.foreArm[size_t(s)] || b == r.hand[size_t(s)])) hidden[i] = 2;
            if (S.mechLeg[s] && (b == r.shin[size_t(s)] || b == r.foot[size_t(s)])) hidden[i] = 2;
        }
    }
    md.indices.clear();
    for (size_t t = 0; t + 2 < src.indices.size(); t += 3) {
        const uint32_t a = src.indices[t], b = src.indices[t + 1], c = src.indices[t + 2];
        if ((hidden[a] && hidden[b] && hidden[c]) || hidden[a] == 2 || hidden[b] == 2 || hidden[c] == 2) continue;
        md.indices.insert(md.indices.end(), {a, b, c});
    }
    return md;
}

/** MakeHuman hair cards on a sculpted character: hair under headwear (or a collar, a cape) is pressed onto the
 * scalp beneath it, cards entirely under it are dropped, and the layers shade the rest (the cards' own root
 * occlusion is kept). Pressing instead of cutting leaves no gaps at the edge of a hat, goggles or a hood. */
MeshData fitHairCards(const Sculptor& S, MeshData md) {
    std::vector<uint8_t> hidden(md.vertices.size());
    float top = -1e9f;
    for (const MeshVertex& v : md.vertices) top = std::max(top, v.py);
    const BodyField& skin = S.mh->field;
    auto skinDist = [&](Vec3 p) { return skin.sample(p, 0xffffffffu, 1.0f); };
    for (size_t i = 0; i < md.vertices.size(); ++i) {
        MeshVertex& v = md.vertices[i];
        Vec3 p{v.px, v.py, v.pz};
        const float nx = float(int32_t(v.normal << 22) >> 22) / 511.0f, ny = float(int32_t(v.normal << 12) >> 22) / 511.0f,
                    nz = float(int32_t(v.normal << 2) >> 22) / 511.0f;
        const Vec3 n = normalize(Vec3{nx, ny, nz});
        float occ = 0;
        for (float hh : {0.012f, 0.025f, 0.05f}) occ += std::clamp((hh - fieldAt(S.layers, p + n * hh, nullptr, false)) / hh, 0.0f, 1.0f);
        v.ao = uint8_t(std::lround(float(v.ao) * (1.0f - 0.7f * occ / 3.0f)));
        // covered: inside a layer, poking just through it (around the head, where hoods are thin shells), or
        // with a layer further out along the hair's normal (lower down the hair may lie on the clothes)
        const bool head = p.y > top - 0.22f;
        bool covered = fieldAt(S.layers, p, nullptr, false) < (head ? 0.003f : -0.002f);
        for (float hh : {0.012f, 0.025f, 0.04f}) covered = covered || fieldAt(S.layers, p + n * hh, nullptr, false) < 0.0f;
        if (!covered) continue;
        hidden[i] = 1;
        const float d = skinDist(p);  // pressed to 3 mm above the skin, under the layer
        constexpr float H = 0.003f;
        const Vec3 g{skinDist(p + Vec3{H, 0, 0}) - skinDist(p - Vec3{H, 0, 0}), skinDist(p + Vec3{0, H, 0}) - skinDist(p - Vec3{0, H, 0}),
                     skinDist(p + Vec3{0, 0, H}) - skinDist(p - Vec3{0, 0, H})};
        if (d > 0.003f && length(g) > 1e-6f) p = p - normalize(g) * (d - 0.003f);
        v.px = p.x, v.py = p.y, v.pz = p.z;
    }
    std::vector<uint32_t> idx;
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
        const uint32_t a = md.indices[t], b = md.indices[t + 1], c = md.indices[t + 2];
        if (hidden[a] && hidden[b] && hidden[c]) continue;
        idx.insert(idx.end(), {a, b, c});
    }
    md.indices = std::move(idx);
    return md;
}

/** A level of detail of a MakeHuman mesh: unused vertices dropped, edges collapsed within `maxError` metres (and
 * down to `targetTriangles` if given). UV seams are open boundaries in the split render mesh and stay put; vertices
 * keep their attributes. */
MeshData simplifyMakeHuman(const MeshData& md, float maxError, size_t targetTriangles = 0) {
    std::vector<Vec3> pos;
    pos.reserve(md.vertices.size());
    for (const MeshVertex& v : md.vertices) pos.push_back({v.px, v.py, v.pz});
    std::vector<uint32_t> idx = md.indices, origin;
    simplifyMesh(pos, idx, maxError, targetTriangles, &origin);
    MeshData out;
    out.indices = std::move(idx);
    for (size_t i = 0; i < pos.size(); ++i) {
        MeshVertex v = md.vertices[origin[i]];
        v.px = pos[i].x, v.py = pos[i].y, v.pz = pos[i].z;
        out.vertices.push_back(v);
        out.skin.push_back(md.skin[origin[i]]);
    }
    return out;
}

/**
 * Hair underlay: the scalp under the hair cards takes the hair's colour (the stubble tint, vertex byte r), so wherever
 * thinner LODs or alpha cut-outs open a gap between cards, hair shows instead of bare skin.
 */
void hairUnderlay(const MeshData& cards, const Mat4& toHead, MeshData& skin) {
    constexpr float BROW_HEIGHT = 0.15f, BEHIND_EARS = -0.02f, NAPE = 0.02f;  // head-local: the face stays skin
    constexpr float CELL = 0.015f;
    auto key = [](Vec3 p) {
        return std::make_tuple(int(std::floor(p.x / CELL)), int(std::floor(p.y / CELL)), int(std::floor(p.z / CELL)));
    };
    std::map<std::tuple<int, int, int>, int> covered;
    for (const MeshVertex& v : cards.vertices) ++covered[key({v.px, v.py, v.pz})];
    for (MeshVertex& v : skin.vertices) {
        const Vec3 l = toHead.transformPoint({v.px, v.py, v.pz});
        const bool scalp = l.y > BROW_HEIGHT || (l.z < BEHIND_EARS && l.y > NAPE);
        if (!scalp) continue;
        const auto [x, y, z] = key({v.px, v.py, v.pz});
        int near = 0;
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dz = -1; dz <= 1; ++dz)
                    if (auto it = covered.find({x + dx, y + dy, z + dz}); it != covered.end()) near += it->second;
        constexpr int FULL = 6;
        const int tint = std::min(255, near * 255 / FULL);
        v.r = uint8_t(std::max<int>(v.r, tint));
    }
}

/** Bones whose skin is the face and scalp: the head and every bone below it in the hierarchy (jaw, eyes). */
std::vector<uint8_t> headBones(const Sculptor& S) {
    const mm::Skeleton& skel = S.mh ? S.mh->skel : S.r.skel;
    std::vector<uint8_t> head(skel.size());
    for (size_t b = 0; b < skel.size(); ++b) {
        for (int p = int(b); p >= 0; p = skel.bones()[size_t(p)].parent)
            if (p == S.r.head) head[b] = 1;
    }
    return head;
}

/** Splits `md` into the triangles whose first vertex is mostly bound to a bone in `inside` and the rest. Vertices are
 * duplicated where the halves meet, so each half has an open edge there that its simplification keeps in place. */
std::pair<MeshData, MeshData> splitByBones(const MeshData& md, const std::vector<uint8_t>& inside) {
    std::pair<MeshData, MeshData> out;
    std::vector<uint32_t> remap[2] = {std::vector<uint32_t>(md.vertices.size(), UINT32_MAX), std::vector<uint32_t>(md.vertices.size(), UINT32_MAX)};
    auto isInside = [&](uint32_t v) {
        const uint8_t b = md.skin.empty() ? 0 : md.skin[v].bone[0];
        return b < inside.size() && inside[b];
    };
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
        const int part = isInside(md.indices[t]) || isInside(md.indices[t + 1]) || isInside(md.indices[t + 2]) ? 0 : 1;
        MeshData& dst = part == 0 ? out.first : out.second;
        for (int k = 0; k < 3; ++k) {
            const uint32_t v = md.indices[t + size_t(k)];
            uint32_t& r = remap[part][v];
            if (r == UINT32_MAX) {
                r = uint32_t(dst.vertices.size());
                dst.vertices.push_back(md.vertices[v]);
                if (!md.skin.empty()) dst.skin.push_back(md.skin[v]);
            }
            dst.indices.push_back(r);
        }
    }
    return out;
}

/** For every vertex of `md` the index of the first vertex at the same position (split normals and UV seams joined). */
std::vector<uint32_t> coincidentVertices(const MeshData& md) {
    constexpr float QUANTUM = 1.0f / 4096.0f;
    std::map<std::tuple<int, int, int>, uint32_t> first;
    std::vector<uint32_t> out(md.vertices.size());
    for (size_t i = 0; i < md.vertices.size(); ++i) {
        const MeshVertex& v = md.vertices[i];
        const auto key = std::make_tuple(int(std::lround(v.px / QUANTUM)), int(std::lround(v.py / QUANTUM)), int(std::lround(v.pz / QUANTUM)));
        out[i] = first.emplace(key, uint32_t(i)).first->second;
    }
    return out;
}

/** Brings a slot mesh down towards `target` triangles without moving its surface more than `maxError` metres: seams,
 * open edges and thin plates stay intact, so a slot that cannot get there keeps more triangles rather than holes. */
MeshData simplifyToTriangles(const MeshData& md, size_t target, float maxError) { return simplifyMakeHuman(md, maxError, target); }

/** Removes the connected pieces of `md` (coincident vertices joined) whose bounding box diagonal is under `minSize`
 * metres: buttons, rivets, buckles and piping that the simplifier cannot merge into their neighbours. The vertices
 * that stay keep their attributes (hard edges, seams). */
void dropSmallPieces(MeshData& md, float minSize) {
    const std::vector<uint32_t> same = coincidentVertices(md);
    std::vector<uint32_t> parent(md.vertices.size());
    for (uint32_t i = 0; i < parent.size(); ++i) parent[i] = i;
    auto root = [&](uint32_t i) {
        while (parent[i] != i) i = parent[i] = parent[parent[i]];
        return i;
    };
    for (uint32_t i = 0; i < parent.size(); ++i) parent[root(i)] = root(same[i]);
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3)
        for (int k = 1; k < 3; ++k) parent[root(md.indices[t + size_t(k)])] = root(md.indices[t]);
    std::vector<Vec3> lo(parent.size(), Vec3{1e9f, 1e9f, 1e9f}), hi(parent.size(), Vec3{-1e9f, -1e9f, -1e9f});
    for (uint32_t i = 0; i < parent.size(); ++i) {
        const MeshVertex& v = md.vertices[i];
        const uint32_t c = root(i);
        lo[c] = {std::min(lo[c].x, v.px), std::min(lo[c].y, v.py), std::min(lo[c].z, v.pz)};
        hi[c] = {std::max(hi[c].x, v.px), std::max(hi[c].y, v.py), std::max(hi[c].z, v.pz)};
    }
    std::vector<uint32_t> kept;
    kept.reserve(md.indices.size());
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
        const uint32_t c = root(md.indices[t]);
        if (length(hi[c] - lo[c]) < minSize) continue;
        kept.insert(kept.end(), {md.indices[t], md.indices[t + 1], md.indices[t + 2]});
    }
    md.indices = std::move(kept);
}

/** Slots the budget leaves as they are: the face and scalp (skin, eyes, lashes, hair cards: their own error-capped
 * and card LODs keep them consistent, a proportional squeeze tears them) and the glowing steam cores. */
bool budgetExempt(int slot) { return slot == SKIN || slot == EYES || slot == LASH || slot == HAIR || slot == GLOW || slot == LIPS; }

/** Slots whose small pieces carry the character (face, eyes, glowing steam cores): never thinned out by size. */
bool keepsSmallPieces(int slot) { return slot == SKIN || slot == EYES || slot == LASH || slot == GLOW || slot == HAIR; }

/** Shares `budget` triangles among the slots of `lod` by their current size and simplifies each slot down to its share;
 * while that is not enough, small separate pieces go first (texture detail stands in for them), then it simplifies again. */
void fitTriangleBudget(CharacterLod& lod, size_t budget, float maxError) {
    constexpr size_t MIN_SLOT_TRIANGLES = 16;
    constexpr double TOLERANCE = 1.05;
    auto outfitTriangles = [&] {
        size_t n = 0;
        for (int s = 0; s < SLOT_COUNT; ++s)
            if (!budgetExempt(s)) n += lod.slots[size_t(s)].indices.size() / 3;
        return n;
    };
    const size_t exempt = lod.triangles() - outfitTriangles();
    budget = budget > exempt ? budget - exempt : budget / 4;  // the face and hair come first; the outfit shares the rest
    constexpr float PIECE_SIZES[] = {0.012f, 0.02f};
    auto shareOut = [&] {
        const size_t total = outfitTriangles();
        if (total <= budget) return;
        for (int s = 0; s < SLOT_COUNT; ++s) {
            MeshData& slot = lod.slots[size_t(s)];
            const size_t tris = slot.indices.size() / 3;
            if (tris == 0 || budgetExempt(s)) continue;
            const size_t share = std::max(MIN_SLOT_TRIANGLES, size_t(double(budget) * double(tris) / double(total)));
            if (share < tris) slot = simplifyToTriangles(slot, share, maxError);
        }
    };
    shareOut();
    for (float minSize : PIECE_SIZES) {
        if (double(outfitTriangles()) <= double(budget) * TOLERANCE) return;
        for (int s = 0; s < SLOT_COUNT; ++s)
            if (!keepsSmallPieces(s) && !lod.slots[size_t(s)].indices.empty()) dropSmallPieces(lod.slots[size_t(s)], minSize);
        shareOut();
    }
}

/** A vertex of a nearer LOD the proxy borrows its attributes from (colours, UVs, skin weights). */
struct ProxyRef {
    Vec3 p;
    const MeshVertex* vertex;
    const SkinInfluence* skin;
};

/** Slots the proxy rebuilds from the character's hull; hair cards and eyes keep their own far meshes. */
bool proxyCovers(int slot) { return slot != HAIR && slot != EYES && slot != LASH && slot != GLOW; }

/**
 * The far LOD as one closed hull: the surface of every layer together (skin, clothes, armour) polygonised at a coarse
 * cell and simplified to `target` triangles. Being one closed surface it collapses far below what the separate layer
 * meshes allow. Each triangle takes the slot of the layer forming the surface at its centre; each vertex the
 * attributes and skin weights of the nearest vertex of `near` in that slot.
 */
void buildProxy(const Sculptor& S, const CharacterLod& near, CharacterLod& proxy, size_t target) {
    constexpr float PROXY_CELL = 0.022f;
    constexpr float UNCAPPED_ERROR = 1.0f;
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (const Layer& L : S.layers) {
        if (L.shapes.empty()) continue;
        lo = {std::min(lo.x, L.lo.x), std::min(lo.y, L.lo.y), std::min(lo.z, L.lo.z)};
        hi = {std::max(hi.x, L.hi.x), std::max(hi.y, L.hi.y), std::max(hi.z, L.hi.z)};
    }
    if (lo.x > hi.x) return;
    std::vector<Layer> solid = S.layers;  // open coats and thin plates as solid volumes: a coarse cell cannot hold a shell
    for (Layer& L : solid) {
        std::erase_if(L.shapes, [](const Shape& sh) { return sh.op == Shape::Hollow || !sh.inProxy; });
        for (Shape& sh : L.shapes)
            if (sh.shellT > 0) sh.shellT = std::max(sh.shellT, PROXY_CELL);
    }
    auto sdf = [&](Vec3 p) { return fieldAt(solid, p, nullptr, true); };
    const Vec3 pad{PROXY_CELL * 2, PROXY_CELL * 2, PROXY_CELL * 2};
    const IsoMesh iso = polygonize(sdf, lo - pad, hi + pad, PROXY_CELL);
    std::vector<Vec3> pos = iso.positions;
    std::vector<uint32_t> idx = iso.indices;
    simplifyMesh(pos, idx, UNCAPPED_ERROR, target);
    std::array<std::vector<ProxyRef>, SLOT_COUNT> refs;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        const MeshData& md = near.slots[size_t(s)];
        for (size_t i = 0; i < md.vertices.size(); ++i)
            refs[size_t(s)].push_back({{md.vertices[i].px, md.vertices[i].py, md.vertices[i].pz}, &md.vertices[i], md.skin.empty() ? nullptr : &md.skin[i]});
    }
    auto surfaceSlot = [&](Vec3 c) {
        int slot = -1;
        float best = 1e9f;
        for (const Layer& L : solid) {
            if (L.shapes.empty() || !proxyCovers(L.slot) || refs[size_t(L.slot)].empty()) continue;
            const float d = L.eval(c, 0);
            if (d < best) best = d, slot = L.slot;
        }
        return slot;
    };
    auto nearest = [&](int slot, Vec3 p) {
        const ProxyRef* best = nullptr;
        float bestD = 1e9f;
        for (const ProxyRef& r : refs[size_t(slot)]) {
            const Vec3 d = r.p - p;
            const float d2 = dot(d, d);
            if (d2 < bestD) bestD = d2, best = &r;
        }
        return best;
    };
    auto normalAt = [&](Vec3 p) {
        const float h = PROXY_CELL * 0.25f;
        return normalize(Vec3{sdf(p + Vec3{h, 0, 0}) - sdf(p - Vec3{h, 0, 0}), sdf(p + Vec3{0, h, 0}) - sdf(p - Vec3{0, h, 0}),
                              sdf(p + Vec3{0, 0, h}) - sdf(p - Vec3{0, 0, h})});
    };
    for (int s = 0; s < SLOT_COUNT; ++s)
        if (proxyCovers(s)) proxy.slots[size_t(s)] = MeshData{};
    std::map<std::pair<int, uint32_t>, uint32_t> made;
    for (size_t t = 0; t + 2 < idx.size(); t += 3) {
        const Vec3 c = (pos[idx[t]] + pos[idx[t + 1]] + pos[idx[t + 2]]) * (1.0f / 3.0f);
        const int slot = surfaceSlot(c);
        if (slot < 0) continue;
        MeshData& md = proxy.slots[size_t(slot)];
        for (int k = 0; k < 3; ++k) {
            const uint32_t vi = idx[t + size_t(k)];
            const auto [it, added] = made.emplace(std::pair{slot, vi}, uint32_t(md.vertices.size()));
            if (added) {
                const ProxyRef* r = nearest(slot, pos[vi]);
                MeshVertex v = *r->vertex;
                v.px = pos[vi].x, v.py = pos[vi].y, v.pz = pos[vi].z;
                v.normal = packNormal(normalAt(pos[vi]));
                md.vertices.push_back(v);
                md.skin.push_back(r->skin ? *r->skin : SkinInfluence{});
            }
            md.indices.push_back(it->second);
        }
    }
}

/** Polygonises one layer at every LOD: simplification, projection back onto the surface, hidden-surface
 * removal against the other layers, ambient occlusion from the whole character and skin weights. */
/** Vertex piece tag (MeshVertex::g): armour slot + 1 for the pieces that take piece colours, 0 for everything else. */
uint8_t pieceTag(int equip) { return equip >= 0 && equip < EQ_ARMOUR_SLOTS ? uint8_t(equip + 1) : 0; }

void meshLayer(const Sculptor& S, size_t li, int lods, LayerMeshes& out) {
    const std::vector<Layer>& layers = S.layers;
    const Layer& L = layers[li];
    if (L.shapes.empty() || L.proxy) return;
    const size_t nb = S.r.skel.size();
    auto field = [&](Vec3 p, const Layer* skip) { return fieldAt(layers, p, skip, true); };
    std::vector<float> w(nb), dist;
    auto sdf = [&](Vec3 p) { return L.eval(p, 0); };
    const Vec3 pad{L.cell * 2, L.cell * 2, L.cell * 2};
    const IsoMesh iso = polygonize(sdf, L.lo - pad, L.hi + pad, L.cell);
    // each LOD simplifies the previous one (cascade): the full surface-nets mesh is decimated once
    std::vector<Vec3> pos = iso.positions;
    std::vector<uint32_t> idx = iso.indices;
    for (int lod = 0; lod < lods; ++lod) {
        // LOD 0 keeps ~1 mm of detail (less on the face), LOD 1 is for mid distance, LOD 2 for crowds far away;
        // smooth hard-surface plates tolerate more
        static constexpr float MAX_ERR[CharacterModel::LODS] = {0.003f, 0.008f, 0.008f}, CELL_ERR[CharacterModel::LODS] = {0.5f, 1.0f, 1.0f};
        const float hard = L.hard ? (lod == 0 ? 2.5f : 2.0f) : 1.0f;
        const int detail = L.slot == GLOW ? 0 : lod;  // glowing gauge faces sit a hair over their bezels: keep them exact
        simplifyMesh(pos, idx, std::min(MAX_ERR[detail], L.cell * CELL_ERR[detail]) * hard);
        const float h = L.cell * 0.25f;
        auto grad = [&](Vec3 p) {
            return Vec3{sdf(p + Vec3{h, 0, 0}) - sdf(p - Vec3{h, 0, 0}), sdf(p + Vec3{0, h, 0}) - sdf(p - Vec3{0, h, 0}),
                        sdf(p + Vec3{0, 0, h}) - sdf(p - Vec3{0, 0, h})} *
                   (0.5f / h);
        };
        // back onto the true surface, then drop triangles buried inside other layers
        std::vector<uint8_t> hidden(pos.size());
        for (size_t i = 0; i < pos.size(); ++i) {
            const Vec3 g = grad(pos[i]);
            const float g2 = dot(g, g);
            if (g2 > 1e-8f) {
                const Vec3 step = g * (sdf(pos[i]) / g2);
                if (length(step) < L.cell) pos[i] -= step;
            }
            hidden[i] = field(pos[i], &L) < -0.004f;
        }
        MeshData& md = out[size_t(lod)];
        std::vector<uint32_t> remap(pos.size(), UINT32_MAX);
        for (size_t t = 0; t + 2 < idx.size(); t += 3) {
            if (hidden[idx[t]] && hidden[idx[t + 1]] && hidden[idx[t + 2]]) continue;
            for (int k = 0; k < 3; ++k) {
                const uint32_t v = idx[t + size_t(k)];
                if (remap[v] == UINT32_MAX) {
                    remap[v] = uint32_t(md.vertices.size());
                    const Vec3 p = pos[v], n = normalize(grad(p));
                    // ambient occlusion from the whole character along the normal
                    float occ = 0;
                    for (float hh : {0.012f, 0.025f, 0.05f, 0.1f})
                        occ += std::clamp((hh - std::min(field(p + n * hh, nullptr), sdf(p + n * hh))) / hh, 0.0f, 1.0f);
                    // the shape this vertex belongs to: rigid binding, and its frame as UV (eyes: iris at the centre)
                    const Shape* own = nullptr;
                    float ownD = 1e9f;
                    for (const Shape& s : L.shapes)
                        if (s.op == Shape::Add) {
                            const float d = std::abs(s.dist(p));
                            if (d < ownD) ownD = d, own = &s;
                        }
                    const Vec3 rel = own ? p - own->c : Vec3{};
                    const float u = own ? dot(rel, own->ax) / std::max(own->r.x, 1e-3f) : 0.0f;
                    const float v2 = own ? dot(rel, own->ay) / std::max(own->r.y, 1e-3f) : 0.0f;
                    md.vertex(p, n, u, v2, uint8_t(L.slot), 0, 0, 1.0f - 0.85f * occ / 4.0f);
                    md.vertices.back().g = pieceTag(L.equip);
                    // skin weights: rigid pieces follow their bones, everything else the anatomy
                    std::fill(w.begin(), w.end(), 0.0f);
                    if (own && own->isRigid) {
                        w[size_t(own->bone)] += 1 - own->w2;
                        if (own->bone2 >= 0) w[size_t(own->bone2)] += own->w2;
                    } else if (S.mh) {
                        S.mh->field.weights(p, w.data(), w.size());
                    } else {
                        dist.clear();
                        float dmin = 1e9f;
                        for (const Shape& s : S.body) {
                            const float d = s.op == Shape::Add ? s.dist(p) : 1e9f;
                            dist.push_back(d);
                            dmin = std::min(dmin, d);
                        }
                        constexpr float sigma = 0.016f;
                        for (size_t k2 = 0; k2 < S.body.size(); ++k2)
                            if (dist[k2] < dmin + sigma * 8) w[size_t(S.body[k2].bone)] += std::exp(-(dist[k2] - dmin) / sigma);
                    }
                    md.skin.push_back(quantize(w));
                }
                md.indices.push_back(remap[v]);
            }
        }
    }
}

void appendMesh(MeshData& dst, MeshData&& src) {
    const auto base = uint32_t(dst.vertices.size());
    dst.vertices.insert(dst.vertices.end(), src.vertices.begin(), src.vertices.end());
    dst.skin.insert(dst.skin.end(), src.skin.begin(), src.skin.end());
    for (uint32_t i : src.indices) dst.indices.push_back(base + i);
}

}  // namespace

const char* archetypeName(Archetype a) {
    switch (a) {
        case Archetype::Hero: return "Schuetze";
        case Archetype::Vanguard: return "Bollwerk";
        case Archetype::Mender: return "Feldscherin";
        case Archetype::Striker: return "Klinge";
        case Archetype::Gunslinger: return "Schuetzin";
        case Archetype::Shieldmaiden: return "Bollwerk-Kriegerin";
        case Archetype::Surgeon: return "Feldscher";
        case Archetype::Reaver: return "Klinge-Kaempfer";
        case Archetype::Scrapper: return "Schrotthund";
        case Archetype::Brute: return "Kesselkoloss";
        case Archetype::Boss: return "Die Druckmeisterin";
        case Archetype::Rustbot: return "Rostlaeufer";
        case Archetype::Ganger: return "Kanalratte";
        case Archetype::Default: return "Grundfigur";
        default: return "?";
    }
}

namespace {
constexpr int GLOW_STEAM_BLUE = 3;
constexpr int DARK_STEEL = 1;      // blue-grey steel that still catches light (palette 0 is near black once metallic)
constexpr int SADDLE_LEATHER = 2;
constexpr int OXBLOOD_COAT = 16;
}  // namespace

Appearance archetypeAppearance(Archetype a) {
    using SC = StyleCategory;
    Appearance p;
    auto st = [&](SC c, int v) { p.styles[size_t(c)] = uint8_t(v); };
    auto wear = [&](std::initializer_list<int> items) {
        for (int id : items) equip(p, id);
    };
    auto col = [&](ColourSlot c, int v) { p.colours[c] = uint8_t(v); };
    auto sl = [&](Slider k, float v) { p.set(k, v); };
    switch (a) {
        // The four class looks follow the concept art in docs/concept/classes_all.png (party.cpp: look 0..3).
        case Archetype::Hero:  // Schuetze: wide hat with goggles, red bandana, long duster with bandolier, boiler tank, steam rifle
            p.species = Species::Human;
            sl(SL_BUILD, 0.12f), sl(SL_MUSCLE, 1.0f), sl(SL_WEIGHT, 0.3f), sl(SL_HEIGHT, 0.78f), sl(SL_AGE, 0.45f), sl(SL_JAW, 0.62f), sl(SL_FACE_LENGTH, 0.58f);
            sl(SL_SHOULDERS, 0.96f), sl(SL_CHEST, 0.84f), sl(SL_ARMS, 0.55f), sl(SL_LEGS, 0.75f), sl(SL_NECK, 0.72f), sl(SL_HEAD, 0.33f);
            st(SC::Hair, int(Hair::Cropped));
            st(SC::FacialHair, int(FacialHair::FullBeard));
            wear({IT_WIDE_HAT, IT_ARMOURED_DUSTER, IT_ROUNDED_PAULDRONS, IT_LEATHER_TROUSERS, IT_SPLINT_BOOTS, IT_RIFLE});
            col(C_SKIN, 3), col(C_HAIR, 1), col(C_EYES, 4), col(C_CLOTH, OXBLOOD_COAT), col(C_CLOTH2, 12), col(C_LEATHER, SADDLE_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Gunslinger:  // Schuetzin: wide hat, short open duster over a bustier, bare midriff, thigh boots, steam rifle
            p.species = Species::Human;
            sl(SL_BUILD, 0.88f), sl(SL_MUSCLE, 0.78f), sl(SL_WEIGHT, 0.03f), sl(SL_HEIGHT, 0.55f), sl(SL_AGE, 0.35f), sl(SL_CHEEKBONES, 0.68f);
            sl(SL_LASHES, 0.75f), sl(SL_WAIST, 0.12f), sl(SL_HIPS, 0.69f), sl(SL_LIP_UPPER, 0.55f);
            sl(SL_CHEST, 0.84f), sl(SL_LEGS, 0.8f), sl(SL_HEAD, 0.37f), sl(SL_ARMS, 0.43f);
            col(C_LIPS, 3);
            st(SC::Hair, int(Hair::Topknot));
            wear({IT_WIDE_HAT, IT_SHORT_DUSTER, IT_PAULDRONS, IT_PLATED_THIGH_BOOTS, IT_BOILER, IT_RIFLE});
            col(C_SKIN, 2), col(C_HAIR, 1), col(C_EYES, 4), col(C_CLOTH, 10), col(C_CLOTH2, 0), col(C_LEATHER, SADDLE_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Vanguard:  // Bollwerk: massive plate with a horn, layered pauldrons, domed helm, tower shield, curved sabre
            p.species = Species::Human;
            sl(SL_BUILD, 0.1f), sl(SL_MUSCLE, 0.85f), sl(SL_WEIGHT, 0.59f), sl(SL_HEIGHT, 1.0f), sl(SL_SHOULDERS, 1.0f), sl(SL_JAW, 0.7f);
            st(SC::Hair, int(Hair::Cropped));  // no beard: the helm is closed
            wear({IT_DOME_HELM, IT_PLATED_HORN, IT_GREAVES, IT_PLATE_BOOTS, IT_PAULDRONS, IT_HAMMER, IT_TOWER_SHIELD});
            col(C_SKIN, 2), col(C_HAIR, 2), col(C_EYES, 1), col(C_CLOTH, 12), col(C_CLOTH2, 11), col(C_LEATHER, SADDLE_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Shieldmaiden:  // Bollwerk-Kriegerin: plate bustier, bare midriff, one huge pauldron, greaves, hammer and tower shield
            p.species = Species::Human;
            sl(SL_BUILD, 0.82f), sl(SL_MUSCLE, 0.85f), sl(SL_WEIGHT, 0.2f), sl(SL_HEIGHT, 0.85f), sl(SL_SHOULDERS, 0.75f), sl(SL_AGE, 0.4f);
            sl(SL_CHEEKBONES, 0.7f), sl(SL_JAW, 0.55f), sl(SL_LASHES, 0.7f), sl(SL_WAIST, 0.4f), sl(SL_HIPS, 0.55f);
            col(C_LIPS, 3);
            st(SC::Hair, int(Hair::Topknot));
            wear({IT_PLATE_BUSTIER, IT_PLATED_THIGH_BOOTS, IT_ASYM_PAULDRONS, IT_HAMMER, IT_TOWER_SHIELD});
            col(C_SKIN, 1), col(C_HAIR, 2), col(C_EYES, 1), col(C_CLOTH, 12), col(C_CLOTH2, 11), col(C_LEATHER, SADDLE_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Mender:  // Feldscher: cream field coat with armband, red sash and medkit, goggles in the hair, lantern staff
            p.species = Species::Human;
            sl(SL_BUILD, 0.9f), sl(SL_WEIGHT, 0.08f), sl(SL_MUSCLE, 0.55f), sl(SL_HEIGHT, 0.5f), sl(SL_AGE, 0.4f), sl(SL_CHEEKBONES, 0.62f), sl(SL_LASHES, 0.75f), sl(SL_LIP_UPPER, 0.55f);
            col(C_LIPS, 1);
            st(SC::Hair, int(Hair::Bun));
            wear({IT_GOGGLES, IT_SHORT_FIELD_COAT, IT_PLATED_THIGH_BOOTS, IT_LANTERN_STAFF});
            col(C_SKIN, 1), col(C_HAIR, 3), col(C_EYES, 2), col(C_CLOTH, 14), col(C_CLOTH2, 12), col(C_LEATHER, SADDLE_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Surgeon:  // Feldscher: long ivory field coat with red cross, brass pauldrons, boiler pack, lantern staff
            p.species = Species::Human;
            sl(SL_BUILD, 0.1f), sl(SL_MUSCLE, 0.7f), sl(SL_WEIGHT, 0.3f), sl(SL_HEIGHT, 0.7f), sl(SL_SHOULDERS, 0.7f), sl(SL_AGE, 0.45f), sl(SL_JAW, 0.66f);
            st(SC::Hair, int(Hair::SweptBack));
            st(SC::FacialHair, int(FacialHair::FullBeard));
            wear({IT_FIELD_COAT, IT_LEATHER_TROUSERS, IT_BUCKLE_BOOTS, IT_PAULDRONS, IT_BOILER, IT_LANTERN_STAFF});
            col(C_SKIN, 3), col(C_HAIR, 0), col(C_EYES, 2), col(C_CLOTH, 14), col(C_CLOTH2, 12), col(C_LEATHER, SADDLE_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Striker:  // Klinge: fitted leather armour, riveted shoulder plates and vambraces, red neckerchief and sash, two cleavers
            p.species = Species::Human;
            sl(SL_BUILD, 0.85f), sl(SL_MUSCLE, 0.68f), sl(SL_WEIGHT, 0.05f), sl(SL_HEIGHT, 0.55f), sl(SL_CHEEKBONES, 0.7f), sl(SL_EYE_TILT, 0.6f);
            sl(SL_LASHES, 0.7f), sl(SL_WAIST, 0.4f);
            col(C_LIPS, 3);
            st(SC::Hair, int(Hair::Topknot));
            wear({IT_LEATHER_BUSTIER, IT_ASYM_PAULDRONS, IT_PLATED_THIGH_BOOTS, IT_CLEAVER, IT_OFF_CLEAVER});
            col(C_SKIN, 2), col(C_HAIR, 0), col(C_EYES, 4), col(C_CLOTH, 1), col(C_CLOTH2, 12), col(C_LEATHER, SADDLE_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Reaver:  // Klinge-Kaempfer: dark leather cuirass, big pauldrons, red scarf and sash, two steam cleavers
            p.species = Species::Human;
            sl(SL_BUILD, 0.08f), sl(SL_MUSCLE, 0.8f), sl(SL_WEIGHT, 0.2f), sl(SL_HEIGHT, 0.7f), sl(SL_SHOULDERS, 0.8f), sl(SL_AGE, 0.35f), sl(SL_JAW, 0.7f);
            st(SC::Hair, int(Hair::Cropped));
            st(SC::FacialHair, int(FacialHair::Goatee));
            wear({IT_LEATHER_ARMOUR, IT_PAULDRONS, IT_LEATHER_LEGGINGS, IT_SPLINT_BOOTS, IT_CLEAVER, IT_OFF_CLEAVER});
            col(C_SKIN, 3), col(C_HAIR, 0), col(C_EYES, 1), col(C_CLOTH, 1), col(C_CLOTH2, 12), col(C_LEATHER, SADDLE_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Scrapper:  // starved scavenger: rags, a crude piston arm, gas mask, glowing oculars
            p.species = Species::Human;
            sl(SL_BUILD, 0.12f), sl(SL_WEIGHT, 0.2f), sl(SL_MUSCLE, 0.45f), sl(SL_AGE, 0.45f), sl(SL_FACE_LENGTH, 0.58f), sl(SL_CHEEKS, 0.3f), sl(SL_JAW, 0.7f);
            st(SC::Hair, int(Hair::Long));
            wear({IT_GAS_MASK, IT_RAGS, IT_TROUSERS, IT_CLEAVER});
            col(C_SKIN, 1), col(C_HAIR, 1), col(C_CLOTH, 7), col(C_CLOTH2, 10), col(C_LEATHER, 1), col(C_METAL, 4), col(C_TRIM, 4), col(C_GLOW, 2);
            p.prosthetics[P_ARM_R] = 2;
            p.prosthetics[P_FACE] = FACE_OCULARS;
            break;
        case Archetype::Brute: p = presetAppearance(Species::Automaton, 2); break;
        case Archetype::Boss:  // the pressure mistress: corseted, caped, hammer fist, boiler pack, steam tail
            p.species = Species::Human;
            sl(SL_BUILD, 0.95f), sl(SL_HEIGHT, 0.8f), sl(SL_MUSCLE, 0.55f), sl(SL_WEIGHT, 0.3f), sl(SL_AGE, 0.42f), sl(SL_CHEEKBONES, 0.78f), sl(SL_EYE_TILT, 0.68f);
            sl(SL_LIP_UPPER, 0.6f), sl(SL_LIP_LOWER, 0.6f), sl(SL_LASHES, 0.92f), sl(SL_CHEST, 0.62f), sl(SL_WAIST, 0.3f), sl(SL_HIPS, 0.62f);
            col(C_LIPS, 4);
            st(SC::Hair, int(Hair::Long));
            wear({IT_CORSET_GLOVES, IT_LEGGINGS, IT_HIGH_BOOTS, IT_MANTLE, IT_SABRE, IT_BOILER});
            col(C_SKIN, 0), col(C_HAIR, 13), col(C_EYES, 0), col(C_CLOTH, 11), col(C_CLOTH2, 0), col(C_LEATHER, 0), col(C_METAL, 0), col(C_TRIM, 1),
                col(C_GLOW, 4);
            p.prosthetics[P_ARM_L] = 3;
            p.prosthetics[P_FACE] = FACE_MONOCLE;
            p.prosthetics[P_EXTRA] = EXTRA_TAIL;
            // pressure exoskeleton of the pump works' matriarch: hydraulic legs
            p.prosthetics[P_LEG_L] = 2;
            p.prosthetics[P_LEG_R] = 2;
            break;
        case Archetype::Rustbot:  // rogue steam automaton / scrap construct: rusted plating, rags, cleaver, red furnace eyes
            p = presetAppearance(Species::Automaton, 0);
            sl(SL_MUSCLE, 0.5f), sl(SL_PLATING, 0.35f), sl(SL_STACKS, 0.65f), sl(SL_SHOULDERS, 0.55f);
            p.unequipAll();
            wear({IT_PAULDRON, IT_RAGS, IT_CLEAVER});
            col(C_SKIN, 1), col(C_METAL, 5), col(C_TRIM, 4), col(C_GLOW, 4), col(C_CLOTH, 10);
            p.prosthetics[P_ARM_L] = 2;
            break;
        case Archetype::Ganger:  // sewer ratfolk ganger: goggles, street jacket with scarf, sabre and cleaver
            p = presetAppearance(Species::Ratfolk, 0);
            sl(SL_BUILD, 0.35f), sl(SL_MUSCLE, 0.6f), sl(SL_WHISKERS, 0.8f);
            wear({IT_GOGGLES, IT_STREET_JACKET, IT_BREECHES, IT_WORK_BOOTS, IT_SABRE, IT_OFF_CLEAVER});
            col(C_SKIN, 4), col(C_CLOTH, 10), col(C_CLOTH2, 7), col(C_LEATHER, 1), col(C_GLOW, 0), col(C_EYES, 9);
            p.prosthetics[P_FACE] = FACE_MONOCLE;
            break;
        case Archetype::Default: p = nakedAppearance(Species::Human, true); break;
        default: break;
    }
    p.sanitize();
    return p;
}

void sculpt::sculptCharacter(Sculptor& S) {
    S.buildBody();
    S.skin();
    S.underwear();
    if (S.automaton()) S.automatonChassis();
    dressOutfit(S);
    S.prosthetics();
    attachWeapons(S);
    for (Layer& L : S.layers) L.finish();
}

int characterLod(float pixels, int previous, const CharacterLodPolicy& policy) {
    auto levelAt = [&](float scale) {
        int lod = 0;
        while (lod < CHARACTER_LODS - 1 && pixels < policy.pixels[size_t(lod)] * scale) ++lod;
        return lod;
    };
    const int nearest = levelAt(1.0f - policy.hysteresis), farthest = levelAt(1.0f + policy.hysteresis);
    if (previous < 0) return levelAt(1.0f);
    return std::clamp(previous, nearest, farthest);
}

float projectedPixels(float height, float distance, float fovY, float viewportHeight) {
    return height * viewportHeight * 0.5f / (std::tan(fovY * 0.5f) * std::max(distance, 0.01f));
}

namespace {
template <size_t N, typename T>
bool parseList(const std::string& s, std::array<T, N>& out) {
    std::array<T, N> v{};
    size_t at = 0;
    for (size_t k = 0; k < N; ++k) {
        size_t used = 0;
        double x = 0;
        try {
            x = std::stod(s.substr(at), &used);
        } catch (...) {
            return false;
        }
        if (x <= 0) return false;
        v[k] = T(x);
        at += used;
        if (k + 1 < N) {
            if (at >= s.size() || s[at] != ',') return false;
            ++at;
        }
    }
    if (at != s.size()) return false;
    out = v;
    return true;
}
}  // namespace

bool parseLodPixels(const std::string& s, CharacterLodPolicy& policy) {
    std::array<float, CHARACTER_LODS - 1> v{};
    if (!parseList(s, v) || v[0] <= v[1]) return false;
    policy.pixels = v;
    return true;
}

bool parseLodTriangles(const std::string& s, CharacterLodPolicy& policy) {
    std::array<uint32_t, CHARACTER_LODS> v{};
    if (!parseList(s, v) || v[0] < v[1] || v[1] < v[2]) return false;
    policy.triangles = v;
    return true;
}

size_t CharacterLod::triangles() const {
    size_t n = 0;
    for (const MeshData& m : slots) n += m.indices.size() / 3;
    return n;
}

Pose characterBindRotations() {
    const HumanoidRig& r = humanoidRig();
    Pose p(r.skel.size());
    // A-pose: arms 24 degrees out and legs slightly apart keep limbs clear of the torso while sculpting
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        p.rotation[size_t(r.upperArm[size_t(s)])] = Quat::axisAngle({0, 0, 1}, sx * 0.42f);
        p.rotation[size_t(r.thigh[size_t(s)])] = Quat::axisAngle({0, 0, 1}, sx * 0.05f);
        p.rotation[size_t(r.foot[size_t(s)])] = Quat::axisAngle({0, 0, 1}, -sx * 0.05f);
    }
    return p;
}

Pose characterTurnaroundPose(float upperArmAngle) {
    const HumanoidRig& r = humanoidRig();
    Pose p = characterBindRotations();
    p.rotation[size_t(r.upperArm[0])] = Quat::axisAngle({0, 0, 1}, upperArmAngle);
    p.rotation[size_t(r.upperArm[1])] = Quat::axisAngle({0, 0, 1}, -upperArmAngle);
    return p;
}

const std::vector<Mat4>& characterBindPose() {
    static const std::vector<Mat4> bind = [] {
        std::vector<Mat4> world;
        computeWorld(humanoidRig().skel, characterBindRotations(), Mat4{}, world);
        return world;
    }();
    return bind;
}

const std::vector<Mat4>& characterInverseBind() {
    static const std::vector<Mat4> inv = [] {
        std::vector<Mat4> v;
        for (const Mat4& m : characterBindPose()) v.push_back(m.inverse());
        return v;
    }();
    return inv;
}

CharacterModel buildCharacter(const Appearance& a, const BuildOptions& opts) {
    CharacterModel m;
    m.lodCount = std::clamp(opts.lods, 1, CharacterModel::LODS);
    Sculptor S(a);
    for (int lod = 0; lod < CHARACTER_LODS; ++lod) S.weaponTriangles[size_t(lod)] = opts.policy.weaponTriangles(lod);
    sculpt::sculptCharacter(S);

    // layers are independent: mesh them in parallel, merge in layer order (deterministic)
    std::vector<LayerMeshes> parts(S.layers.size());
    auto work = [&](int begin, int end) {
        for (int i = begin; i < end; ++i) meshLayer(S, size_t(i), m.lodCount, parts[size_t(i)]);
    };
    const int n = int(S.layers.size());
    if (opts.jobs) opts.jobs->parallelFor(n, 1, work);
    else work(0, n);
    for (size_t i = 0; i < parts.size(); ++i)
        for (int lod = 0; lod < m.lodCount; ++lod) appendMesh(m.lods[size_t(lod)].slots[size_t(S.layers[i].slot)], std::move(parts[i][size_t(lod)]));
    if (S.mh) {
        const MeshData* parts3[3] = {&S.mh->body, &S.mh->eyes, &S.mh->lashes};
        const int slots[3] = {SKIN, EYES, LASH};
        for (int k = 0; k < 3; ++k) {
            if (parts3[k]->indices.empty()) continue;
            MeshData src = *parts3[k];
            if (slots[k] == SKIN) beardShadow(*S.mh, S.look.facialHair(), S.r.head, src);  // stubble under the cards
            const MeshData fitted = fitMakeHumanMesh(S, src);
            // the face keeps the MakeHuman detail (a few millimetres move lips, lids and nose); the body under the
            // clothes may coarsen more. Split at the neck: the cut is an open edge both halves keep, so no crack opens
            static constexpr float HEAD_ERR[CharacterModel::LODS] = {0.0f, 0.0025f, 0.006f};
            static constexpr float BODY_ERR[CharacterModel::LODS] = {0.002f, 0.006f, 0.009f};
            const auto [head, body] = splitByBones(fitted, headBones(S));
            for (int lod = 0; lod < m.lodCount; ++lod) {
                if (slots[k] == LASH && lod == 2) continue;  // invisible at crowd distance
                MeshData& dst = m.lods[size_t(lod)].slots[size_t(slots[k])];
                appendMesh(dst, simplifyMakeHuman(head, HEAD_ERR[lod]));
                appendMesh(dst, simplifyMakeHuman(body, BODY_ERR[lod]));
            }
        }
        // hair cards (the sculptor left the hair out for these styles); simplified on one side, then doubled
        if (const int style = hairProxyStyle(S.look); style >= 0) {
            // sculpted facial hair shares the slot: its UVs (unused by its shading) must not look like a card's
            for (int lod = 0; lod < m.lodCount; ++lod)
                for (MeshVertex& v : m.lods[size_t(lod)].slots[HAIR].vertices) v.u = v.v = 0;
            const MeshData cards = fitHairCards(S, fitHairStyle(*S.mh, style));
            const Mat4 toHead = S.B[size_t(S.r.head)].inverse();
            for (int lod = 0; lod < m.lodCount; ++lod) hairUnderlay(cards, toHead, m.lods[size_t(lod)].slots[SKIN]);
            // LOD 0 keeps every card (fewer leave holes in the dense styles up close). Cards barely simplify
            // (their open edges stay), so the far LODs keep fewer whole cards instead: the
            // outermost by the style's own occlusion (not the outfit's: a collar must not make the hair go
            // first). One sheet per card, drawn from both sides. The proxies' cards are connected sheets: even LOD 0
            // collapses their inside within a millimetre or two (open borders stay, so every sheet keeps its outline
            // and the strand texture carries the detail).
            static constexpr size_t HAIR_TRIS[CharacterModel::LODS] = {9000, 900, 150};
            static constexpr float HAIR_ERR[CharacterModel::LODS] = {0.0015f, 0.004f, 0.012f};
            for (int lod = 0; lod < m.lodCount && !cards.indices.empty(); ++lod) {
                MeshData l = simplifyMakeHuman(reduceHairCards(cards, HAIR_TRIS[lod], lod == 2), HAIR_ERR[lod]);
                appendMesh(m.lods[size_t(lod)].slots[HAIR], std::move(l));
            }
        }
    }
    // procedural beard cards on MakeHuman faces (the sculptor leaves their facial hair out)
    if (S.mh && S.look.facialHair() != FacialHair::None) {
        const MeshData beard = beardCards(*S.mh, S.look.facialHair(), S.seed, S.r.head);
        static constexpr int EVERY[CharacterModel::LODS] = {1, 2, 0};  // cards cannot collapse: every n-th; the proxy
        for (int lod = 0; lod < m.lodCount && !beard.indices.empty(); ++lod) {  // keeps only the stubble painted on the skin
            if (EVERY[lod] == 0) continue;
            MeshData l = fitHairCards(S, everyNthBeardCard(beard, EVERY[lod]));
            if (hairProxyStyle(S.look) < 0) addHairBackFaces(l);  // with hair cards the slot is drawn from both sides
            appendMesh(m.lods[size_t(lod)].slots[HAIR], std::move(l));
        }
    }
    // hand-modelled armour: simplified per LOD (like the sculpted layers), skinned 100 % to its bone
    static constexpr float MODELLED_ERR[CharacterModel::LODS] = {0.003f, 0.009f, 0.012f};
    for (const Sculptor::Modelled& part : S.modelled)
        for (int lod = 0; lod < m.lodCount; ++lod) {
            static constexpr float MODELLED_MIN_PART[CharacterModel::LODS] = {0.012f, 0.025f, 0.06f};  // rivets, then bosses
            mm::hs::Soup soup = part.soup;
            if (lod > 0) mm::hs::dropSmall(soup, MODELLED_MIN_PART[lod]);
            mm::hs::simplify(soup, MODELLED_ERR[lod]);
            MeshData md = mm::hs::toMesh(soup, part.crease);
            SkinInfluence inf;
            inf.bone[0] = uint8_t(part.bone);
            inf.weight[0] = 255;
            md.skin.assign(md.vertices.size(), inf);
            if (part.bone2 >= 0) {
                const Vec3 axis = part.gb - part.ga;
                const float len2 = dot(axis, axis);
                for (size_t i = 0; i < md.vertices.size(); ++i) {
                    const float t = len2 > 1e-10f ? std::clamp(dot(Vec3{md.vertices[i].px, md.vertices[i].py, md.vertices[i].pz} - part.ga, axis) / len2, 0.0f, 1.0f) : 0.0f;
                    const int w2 = int(std::lround(255.0f * std::clamp(part.w2a + (part.w2b - part.w2a) * t, 0.0f, 1.0f)));
                    SkinInfluence& s = md.skin[i];
                    s.bone[1] = uint8_t(part.bone2);
                    s.weight[1] = uint8_t(w2);
                    s.weight[0] = uint8_t(255 - w2);
                }
            }
            for (MeshVertex& v : md.vertices) v.g = pieceTag(part.equip);
            appendMesh(m.lods[size_t(lod)].slots[size_t(part.slot)], std::move(md));
        }
    m.rigid = std::move(S.rigid);
    constexpr int PROXY_LOD = CHARACTER_LODS - 1;
    if (m.lodCount == CHARACTER_LODS) {
        size_t kept = 0;
        for (int s = 0; s < SLOT_COUNT; ++s)
            if (!proxyCovers(s)) kept += m.lods[PROXY_LOD].slots[size_t(s)].indices.size() / 3;
        const size_t body = opts.policy.bodyTriangles(PROXY_LOD);
        buildProxy(S, m.lods[PROXY_LOD - 1], m.lods[PROXY_LOD], body > kept + 64 ? body - kept : 64);
    }
    static constexpr float BUDGET_ERROR[CharacterModel::LODS] = {0.006f, 0.014f, 0.02f};
    for (int lod = 0; lod < m.lodCount; ++lod) {
        size_t weapons = 0;
        for (const RigidPart& p : m.rigid) weapons += p.lods[size_t(lod)].indices.size() / 3;
        const size_t budget = opts.policy.triangles[size_t(lod)];
        fitTriangleBudget(m.lods[size_t(lod)], budget > weapons ? std::max<size_t>(budget - weapons, opts.policy.bodyTriangles(lod) / 2) : opts.policy.bodyTriangles(lod) / 2,
                          BUDGET_ERROR[lod]);
    }
    m.vents = std::move(S.vents);
    m.skel = S.mh ? S.mh->skel : S.r.skel;
    for (const Mat4& b : S.B) m.inverseBind.push_back(b.inverse());
    return m;
}

}  // namespace game
