#include "game/content/characters.hpp"
#include "game/content/carved_body.hpp"
#include "game/content/carved_head.hpp"
#include "game/content/character_parts.hpp"
#include "game/content/curved_skin.hpp"
#include "game/content/humanbeard.hpp"
#include "game/content/humanface.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <mutex>
#include <numeric>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>

#include "engine/core/jobs.hpp"
#include "engine/render/glb_loader.hpp"
#include "engine/render/isosurface.hpp"
#include "engine/render/simplify.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/items.hpp"
#include "game/content/relic_looks.hpp"
#include "game/content/sculpt.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;
using sculpt::Layer;
using sculpt::Sculptor;
using sculpt::Shape;

MeshData simplifyMakeHuman(const MeshData& md, float maxError, size_t targetTriangles) {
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

void leaveFeetBare(const Sculptor& S, MeshData& boot) {
    constexpr float SHAFT_ENDS_ABOVE_ANKLE = 0.045f;
    const float hem = S.P(S.r.foot[0], {0, 0, 0}).y + SHAFT_ENDS_ABOVE_ANKLE;
    std::vector<uint32_t> kept;
    for (size_t t = 0; t + 2 < boot.indices.size(); t += 3) {
        const std::array<uint32_t, 3> corners{boot.indices[t], boot.indices[t + 1], boot.indices[t + 2]};
        const bool reachesShaft = std::any_of(corners.begin(), corners.end(), [&](uint32_t i) { return boot.vertices[i].py > hem; });
        if (reachesShaft) kept.insert(kept.end(), corners.begin(), corners.end());
    }
    boot.indices = std::move(kept);
    for (MeshVertex& v : boot.vertices) v.py = std::max(v.py, hem);
}

void bareHandsAndFeet(const Sculptor& S, MeshData& skin) {
    for (size_t i = 0; i < skin.vertices.size(); ++i) {
        int bare = 0;
        for (int k = 0; k < 4; ++k)
            for (int bone : {S.r.hand[0], S.r.hand[1], S.r.foot[0], S.r.foot[1]})
                if (skin.skin[i].bone[k] == bone) bare += skin.skin[i].weight[k];
        skin.vertices[i].r = uint8_t(std::min(bare, 255));
    }
}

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

constexpr float HAIRLINE_FADE = 0.012f, STRIP_ROOT_SHADOW = 0.009f;
constexpr float HAIR_NORMAL_STEP = 0.003f;
constexpr float STRAY_HAIR_SHARE = 0.1f;
constexpr float FACIAL_HAIR_LEAST_AO = 0.6f;
constexpr float SHAVED_SCALP_DENSITY = 0.75f;

bool isGrownFacialHair(const Layer& L) {
    return std::any_of(L.shapes.begin(), L.shapes.end(), [](const Shape& s) { return s.growth != nullptr; });
}

std::vector<uint8_t> facialHairCrumbs(const std::vector<uint32_t>& indices, const std::vector<uint8_t>& buried) {
    constexpr size_t SMALLEST_ISLAND_TRIANGLES = 24;
    std::vector<uint32_t> parent(buried.size());
    std::iota(parent.begin(), parent.end(), 0u);
    auto root = [&](uint32_t v) {
        while (parent[v] != v) v = parent[v] = parent[parent[v]];
        return v;
    };
    auto isBuried = [&](size_t t) { return buried[indices[t]] && buried[indices[t + 1]] && buried[indices[t + 2]]; };
    for (size_t t = 0; t + 2 < indices.size(); t += 3) {
        if (isBuried(t)) continue;
        parent[root(indices[t + 1])] = root(indices[t]);
        parent[root(indices[t + 2])] = root(indices[t]);
    }
    std::vector<size_t> islandTriangles(buried.size());
    for (size_t t = 0; t + 2 < indices.size(); t += 3)
        if (!isBuried(t)) ++islandTriangles[root(indices[t])];
    std::vector<uint8_t> crumb(indices.size() / 3);
    for (size_t t = 0; t + 2 < indices.size(); t += 3) crumb[t / 3] = !isBuried(t) && islandTriangles[root(indices[t])] < SMALLEST_ISLAND_TRIANGLES;
    return crumb;
}

float hairShadowDensity(const std::vector<Layer>& layers, Vec3 p) {
    float density = 0;
    for (const Layer& L : layers) {
        if (L.slot != HAIR || isGrownFacialHair(L)) continue;
        const Vec3 outside{std::max({L.lo.x - p.x, 0.0f, p.x - L.hi.x}), std::max({L.lo.y - p.y, 0.0f, p.y - L.hi.y}),
                           std::max({L.lo.z - p.z, 0.0f, p.z - L.hi.z})};
        if (length(outside) > HAIRLINE_FADE) continue;
        const float t = std::clamp(1.0f - L.eval(p, 0) / HAIRLINE_FADE, 0.0f, 1.0f);
        const float nearHair = t * t * (3 - 2 * t);
        density = std::max(density, L.proxy ? nearHair * SHAVED_SCALP_DENSITY : nearHair);
    }
    return density;
}

std::vector<Vec3> stripRoots(const mm::hs::Soup& strips) {
    std::vector<Vec3> roots;
    for (size_t i = 0; i < strips.p.size(); ++i)
        if (strips.uv[i].y == 0.0f) roots.push_back(strips.p[i]);
    return roots.empty() ? strips.p : roots;
}

void hairShadow(const Sculptor& S, MeshData& skin) {
    for (MeshVertex& v : skin.vertices) {
        const float density = hairShadowDensity(S.layers, {v.px, v.py, v.pz});
        v.r = std::max(v.r, uint8_t(std::lround(255.0f * density)));
    }
    if (!S.mh) return;
    const float minHairY = S.mh->eyeMid.y + 0.03f;
    const float fade = HAIRLINE_FADE * 1.4f;
    const float fade2 = fade * fade;
    for (const Sculptor::Modelled& part : S.modelled) {
        if (part.slot != HAIR || part.soup.p.empty()) continue;
        const bool strips = !part.soup.uv.empty();
        const std::vector<Vec3> hair = strips ? stripRoots(part.soup) : part.soup.p;
        Vec3 lo = hair.front(), hi = hair.front();
        for (const Vec3& p : hair) {
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        }
        if (hi.y < minHairY) continue;
        const float reach = strips ? STRIP_ROOT_SHADOW : fade;
        const float lowestShadow = strips ? lo.y - fade : S.mh->eyeMid.y - 0.02f;
        for (MeshVertex& v : skin.vertices) {
            if (v.py < lowestShadow) continue;
            if (v.px < lo.x - fade || v.px > hi.x + fade || v.py < lo.y - fade || v.py > hi.y + fade || v.pz < lo.z - fade || v.pz > hi.z + fade) continue;
            const Vec3 vp{v.px, v.py, v.pz};
            float best2 = fade2;
            for (const Vec3& hp : hair) {
                const Vec3 d = vp - hp;
                best2 = std::min(best2, dot(d, d));
            }
            const float t = std::clamp(1.0f - std::sqrt(best2) / reach, 0.0f, 1.0f);
            v.r = std::max(v.r, uint8_t(std::lround(255.0f * t * t * (3.0f - 2.0f * t))));
        }
    }
}

Vec3 closestPointOnTri(Vec3 p, Vec3 a, Vec3 b, Vec3 c) {
    const Vec3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;
    const Vec3 bp = p - b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) return a + ab * (d1 / (d1 - d3));
    const Vec3 cp = p - c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) return a + ac * (d2 / (d2 - d6));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const float denom = 1.0f / (va + vb + vc);
    return a + ab * (vb * denom) + ac * (vc * denom);
}

void bakeSkinContactAO(const Sculptor& S, const std::vector<const MeshData*>& garments, MeshData& skin) {
    const size_t nv = skin.vertices.size();
    if (nv == 0 || skin.indices.empty()) return;
    auto weldKey = [](Vec3 p) -> uint64_t {
        const int x = int(std::lround(p.x * 2000.0f)) + 1048576;
        const int y = int(std::lround(p.y * 2000.0f)) + 1048576;
        const int z = int(std::lround(p.z * 2000.0f)) + 1048576;
        return (uint64_t(uint32_t(x)) << 42) | (uint64_t(uint32_t(y)) << 21) | uint64_t(uint32_t(z));
    };
    std::unordered_map<uint64_t, uint32_t> weldMap;
    weldMap.reserve(nv);
    std::vector<uint32_t> wid(nv);
    std::vector<Vec3> wpos;
    std::vector<Vec3> wnrm;
    wpos.reserve(nv);
    wnrm.reserve(nv);
    for (size_t i = 0; i < nv; ++i) {
        const MeshVertex& v = skin.vertices[i];
        const Vec3 p{v.px, v.py, v.pz};
        const float nx = float(int32_t(v.normal << 22) >> 22) / 511.0f, ny = float(int32_t(v.normal << 12) >> 22) / 511.0f,
                    nz = float(int32_t(v.normal << 2) >> 22) / 511.0f;
        const Vec3 n{nx, ny, nz};
        const uint64_t k = weldKey(p);
        const auto [it, inserted] = weldMap.emplace(k, uint32_t(wpos.size()));
        if (inserted) {
            wpos.push_back(p);
            wnrm.push_back(n);
        } else {
            wnrm[it->second] += n;
        }
        wid[i] = it->second;
    }
    const size_t nw = wpos.size();
    for (Vec3& n : wnrm) n = length(n) > 1e-6f ? normalize(n) : Vec3{0, 1, 0};
    std::vector<Vec3> nsum(nw, Vec3{0, 0, 0});
    std::vector<float> elen(nw, 0.0f);
    std::vector<uint32_t> cnt(nw, 0);
    std::vector<std::vector<uint32_t>> adj(nw);
    for (size_t t = 0; t + 2 < skin.indices.size(); t += 3) {
        const uint32_t w[3] = {wid[skin.indices[t]], wid[skin.indices[t + 1]], wid[skin.indices[t + 2]]};
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = w[k], b = w[(k + 1) % 3];
            if (a == b) continue;
            const Vec3 d = wpos[b] - wpos[a];
            const float l = length(d);
            nsum[a] += d, elen[a] += l, ++cnt[a];
            nsum[b] -= d, elen[b] += l, ++cnt[b];
            adj[a].push_back(b);
            adj[b].push_back(a);
        }
    }
    constexpr float CONTACT_R = 0.032f;
    constexpr float CONTACT_R2 = CONTACT_R * CONTACT_R;
    auto cellKey = [](int x, int y, int z) -> uint64_t {
        return (uint64_t(uint32_t(x + 1048576)) << 42) | (uint64_t(uint32_t(y + 1048576)) << 21) | uint64_t(uint32_t(z + 1048576));
    };
    auto cellOf = [](float v) { return int(std::floor(v / CONTACT_R)); };
    struct OccTri {
        Vec3 a, b, c;
    };
    std::vector<OccTri> tris;
    for (const MeshData* g : garments) {
        for (size_t t = 0; t + 2 < g->indices.size(); t += 3) {
            const MeshVertex& va = g->vertices[g->indices[t]];
            const MeshVertex& vb = g->vertices[g->indices[t + 1]];
            const MeshVertex& vc = g->vertices[g->indices[t + 2]];
            tris.push_back({{va.px, va.py, va.pz}, {vb.px, vb.py, vb.pz}, {vc.px, vc.py, vc.pz}});
        }
    }
    for (const Sculptor::Modelled& part : S.modelled) {
        for (size_t t = 0; t + 2 < part.soup.idx.size(); t += 3) {
            tris.push_back({part.soup.p[part.soup.idx[t]], part.soup.p[part.soup.idx[t + 1]], part.soup.p[part.soup.idx[t + 2]]});
        }
    }
    std::unordered_map<uint64_t, std::vector<uint32_t>> grid;
    grid.reserve(tris.size() / 2 + 16);
    for (uint32_t ti = 0; ti < uint32_t(tris.size()); ++ti) {
        const OccTri& tr = tris[ti];
        const int x0 = cellOf(std::min({tr.a.x, tr.b.x, tr.c.x}) - CONTACT_R), x1 = cellOf(std::max({tr.a.x, tr.b.x, tr.c.x}) + CONTACT_R);
        const int y0 = cellOf(std::min({tr.a.y, tr.b.y, tr.c.y}) - CONTACT_R), y1 = cellOf(std::max({tr.a.y, tr.b.y, tr.c.y}) + CONTACT_R);
        const int z0 = cellOf(std::min({tr.a.z, tr.b.z, tr.c.z}) - CONTACT_R), z1 = cellOf(std::max({tr.a.z, tr.b.z, tr.c.z}) + CONTACT_R);
        if (x1 - x0 > 6 || y1 - y0 > 6 || z1 - z0 > 6) continue;
        for (int z = z0; z <= z1; ++z)
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) grid[cellKey(x, y, z)].push_back(ti);
    }
    std::vector<float> aoMul(nw, 1.0f);
    for (size_t wi = 0; wi < nw; ++wi) {
        const Vec3 p = wpos[wi], n = wnrm[wi];
        float cavity = 0.0f;
        if (cnt[wi] > 0 && elen[wi] > 1e-6f) {
            const float meanEdge = elen[wi] / float(cnt[wi]);
            const Vec3 meanDelta = nsum[wi] / float(cnt[wi]);
            cavity = std::clamp(dot(meanDelta, n) / std::max(meanEdge, 1e-4f) * 1.05f, 0.0f, 1.0f);
        }
        float contact = 0.0f;
        const auto it = grid.find(cellKey(cellOf(p.x), cellOf(p.y), cellOf(p.z)));
        if (it != grid.end()) {
            for (uint32_t ti : it->second) {
                const OccTri& tr = tris[ti];
                const Vec3 q = closestPointOnTri(p, tr.a, tr.b, tr.c);
                const Vec3 d = q - p;
                const float d2 = dot(d, d);
                if (d2 >= CONTACT_R2) continue;
                const float proj = dot(d, n);
                if (proj < -0.005f) continue;
                const float t = 1.0f - std::sqrt(std::max(d2, 1e-8f)) / CONTACT_R;
                const float smooth = t * t * (3.0f - 2.0f * t);
                const float side = std::clamp((proj + 0.005f) / 0.015f, 0.0f, 1.0f);
                contact = std::max(contact, smooth * side);
            }
        }
        aoMul[wi] = (1.0f - 0.20f * cavity) * (1.0f - 0.32f * contact);
    }
    std::vector<float> tmp(nw);
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t wi = 0; wi < nw; ++wi) {
            if (adj[wi].empty()) {
                tmp[wi] = aoMul[wi];
                continue;
            }
            float acc = 0.0f;
            for (uint32_t nb : adj[wi]) acc += aoMul[nb];
            tmp[wi] = 0.55f * aoMul[wi] + 0.45f * (acc / float(adj[wi].size()));
        }
        aoMul.swap(tmp);
    }
    for (size_t i = 0; i < nv; ++i) {
        MeshVertex& v = skin.vertices[i];
        v.ao = uint8_t(std::clamp(std::lround(float(v.ao) * aoMul[wid[i]]), 88l, 255l));
    }
}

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
        for (float hh : {0.012f, 0.025f, 0.05f, 0.1f}) occ += std::clamp((hh - fieldAt(S.layers, p + n * hh, nullptr, false)) / hh, 0.0f, 1.0f);
        v.ao = uint8_t(std::lround(255.0f * (1.0f - 0.72f * occ / 4.0f)));
        hidden[i] = fieldAt(S.layers, p, nullptr, false) < -0.004f;
        if (!hidden[i])
            for (const Layer& L : S.layers)
                if (L.equip >= 0 && !L.proxy && p.x >= L.lo.x && p.x <= L.hi.x && p.y >= L.lo.y && p.y <= L.hi.y && p.z >= L.lo.z &&
                    p.z <= L.hi.z && L.eval(p, 0) < -0.0015f) {
                    hidden[i] = 1;
                    break;
                }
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

/** Splits `md` into `parts` meshes by `partOf(first index of a triangle)`. Vertices are duplicated where parts meet, so
 * each part has an open edge there that its simplification keeps in place. */
template <class PartOf>
std::vector<MeshData> splitTriangles(const MeshData& md, size_t parts, PartOf partOf) {
    std::vector<MeshData> out(parts);
    std::vector<std::vector<uint32_t>> remap(parts, std::vector<uint32_t>(md.vertices.size(), UINT32_MAX));
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
        const size_t part = partOf(t);
        MeshData& dst = out[part];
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

enum SkinPart : size_t { SKIN_HEAD, SKIN_UNDERWEAR_EDGE, SKIN_BODY, SKIN_PARTS };

std::vector<MeshData> splitSkin(const Sculptor& S, const MeshData& md, bool paintedUnderwear) {
    const std::vector<uint8_t> head = headBones(S);
    const std::vector<uint8_t>& marks = humanUnderwearMarks();
    const uint8_t pattern = !paintedUnderwear || marks.size() != md.vertices.size() ? 0
                            : feminineSkin(S.look)                               ? uint8_t(UW_FEMININE_BRIEFS | UW_FEMININE_TOP)
                                                                                 : uint8_t(UW_MASCULINE_BRIEFS);
    auto inHead = [&](uint32_t v) {
        const uint8_t b = md.skin.empty() ? 0 : md.skin[v].bone[0];
        return b < head.size() && head[b];
    };
    return splitTriangles(md, SKIN_PARTS, [&](size_t t) {
        const uint32_t* tri = &md.indices[t];
        if (inHead(tri[0]) || inHead(tri[1]) || inHead(tri[2])) return SKIN_HEAD;
        if ((marks.empty() ? 0 : (marks[tri[0]] | marks[tri[1]] | marks[tri[2]])) & pattern) return SKIN_UNDERWEAR_EDGE;
        return SKIN_BODY;
    });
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

std::vector<uint32_t> connectedPieces(const MeshData& md) {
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
    std::vector<uint32_t> piece(parent.size());
    for (uint32_t i = 0; i < parent.size(); ++i) piece[i] = root(i);
    return piece;
}

void dropSmallPieces(MeshData& md, float minSize) {
    const std::vector<uint32_t> piece = connectedPieces(md);
    std::vector<Vec3> lo(piece.size(), Vec3{1e9f, 1e9f, 1e9f}), hi(piece.size(), Vec3{-1e9f, -1e9f, -1e9f});
    for (uint32_t i = 0; i < piece.size(); ++i) {
        const MeshVertex& v = md.vertices[i];
        const uint32_t c = piece[i];
        lo[c] = {std::min(lo[c].x, v.px), std::min(lo[c].y, v.py), std::min(lo[c].z, v.pz)};
        hi[c] = {std::max(hi[c].x, v.px), std::max(hi[c].y, v.py), std::max(hi[c].z, v.pz)};
    }
    std::vector<uint32_t> kept;
    kept.reserve(md.indices.size());
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
        const uint32_t c = piece[md.indices[t]];
        if (length(hi[c] - lo[c]) < minSize) continue;
        kept.insert(kept.end(), {md.indices[t], md.indices[t + 1], md.indices[t + 2]});
    }
    md.indices = std::move(kept);
}

void dropMinorPieces(MeshData& md, float minShare) {
    const std::vector<uint32_t> piece = connectedPieces(md);
    std::vector<uint32_t> triangles(piece.size());
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3) ++triangles[piece[md.indices[t]]];
    const uint32_t largest = triangles.empty() ? 0 : *std::max_element(triangles.begin(), triangles.end());
    std::vector<uint32_t> kept;
    kept.reserve(md.indices.size());
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
        if (float(triangles[piece[md.indices[t]]]) < minShare * float(largest)) continue;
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
    std::vector<Vec3> pos;
    std::vector<uint32_t> idx;
    float usedCell = PROXY_CELL;
    for (float cell = PROXY_CELL; cell <= 0.045f; cell *= 1.25f) {
        if (cell > PROXY_CELL)
            for (Layer& L : solid)
                for (Shape& sh : L.shapes)
                    if (sh.shellT > 0) sh.shellT = std::max(sh.shellT, cell);
        const Vec3 pad{cell * 2, cell * 2, cell * 2};
        const IsoMesh iso = polygonize(sdf, lo - pad, hi + pad, cell);
        std::vector<Vec3> cpos = iso.positions;
        std::vector<uint32_t> cidx = iso.indices;
        simplifyMesh(cpos, cidx, UNCAPPED_ERROR, target);
        if (idx.empty() || cidx.size() < idx.size()) {
            pos = std::move(cpos);
            idx = std::move(cidx);
            usedCell = cell;
        }
        if (idx.size() / 3 <= target + target / 8) break;
    }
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
        const float h = usedCell * 0.25f;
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

void unwrapHairSeam(MeshData& md) {
    constexpr float TURN = float(sculpt::HAIR_TILES_AROUND);
    std::vector<uint32_t> shifted(md.vertices.size(), UINT32_MAX);
    for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
        float lo = 1e9f, hi = -1e9f;
        for (int k = 0; k < 3; ++k) lo = std::min(lo, md.vertices[md.indices[t + size_t(k)]].u), hi = std::max(hi, md.vertices[md.indices[t + size_t(k)]].u);
        if (hi - lo < TURN * 0.5f) continue;
        for (int k = 0; k < 3; ++k) {
            uint32_t& i = md.indices[t + size_t(k)];
            if (md.vertices[i].u >= 0) continue;
            if (shifted[i] == UINT32_MAX) {
                shifted[i] = uint32_t(md.vertices.size());
                MeshVertex copy = md.vertices[i];
                copy.u += TURN;
                md.vertices.push_back(copy);
                md.skin.push_back(md.skin[i]);
            }
            i = shifted[i];
        }
    }
}

float simplifyError(const Layer& L, int lod) {
    static constexpr float MAX_ERR[CharacterModel::LODS] = {0.003f, 0.008f, 0.008f}, CELL_ERR[CharacterModel::LODS] = {0.5f, 1.0f, 1.0f};
    static constexpr float HAIR_MAX_ERR[CharacterModel::LODS] = {0.001f, 0.006f, 0.016f};
    static constexpr float SCALP_HAIR_MAX_ERR[CharacterModel::LODS] = {0.0008f, 0.005f, 0.014f};
    if (L.slot == HAIR) return isGrownFacialHair(L) ? HAIR_MAX_ERR[lod] : SCALP_HAIR_MAX_ERR[lod];
    const float hardSurfaceTolerance = L.hard ? (lod == 0 ? 2.5f : 2.0f) : 1.0f;
    const bool glowFaceOverBezel = L.slot == GLOW;
    const int detail = glowFaceOverBezel ? 0 : lod;
    const float error = std::min(MAX_ERR[detail], L.cell * CELL_ERR[detail]) * hardSurfaceTolerance;
    return error;
}

bool isScalpHair(const Layer& L) { return L.slot == HAIR && !L.proxy && !L.shapes.empty() && !isGrownFacialHair(L); }

size_t simplifyTarget(const std::vector<Layer>& layers, const Layer& L, int lod) {
    static constexpr size_t SCALP_HAIR_TRIANGLES[CharacterModel::LODS] = {3600, 520, 120};
    if (!isScalpHair(L)) return 0;
    const auto scalpLayers = size_t(std::count_if(layers.begin(), layers.end(), isScalpHair));
    return SCALP_HAIR_TRIANGLES[lod] / scalpLayers;
}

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
    const bool grownFacialHair = isGrownFacialHair(L);
    // each LOD simplifies the previous one (cascade): the full surface-nets mesh is decimated once
    std::vector<Vec3> pos = iso.positions;
    std::vector<uint32_t> idx = iso.indices;
    for (int lod = 0; lod < lods; ++lod) {
        simplifyMesh(pos, idx, simplifyError(L, lod), simplifyTarget(layers, L, lod));
        const float h = L.cell * 0.25f;
        auto gradient = [&](Vec3 p, float step) {
            return Vec3{sdf(p + Vec3{step, 0, 0}) - sdf(p - Vec3{step, 0, 0}), sdf(p + Vec3{0, step, 0}) - sdf(p - Vec3{0, step, 0}),
                        sdf(p + Vec3{0, 0, step}) - sdf(p - Vec3{0, 0, step})} *
                   (0.5f / step);
        };
        auto grad = [&](Vec3 p) { return gradient(p, h); };
        const float normalStep = L.slot == HAIR ? std::max(h, HAIR_NORMAL_STEP) : h;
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
        const std::vector<uint8_t> crumbs = grownFacialHair ? facialHairCrumbs(idx, hidden) : std::vector<uint8_t>(idx.size() / 3);
        for (size_t t = 0; t + 2 < idx.size(); t += 3) {
            if (crumbs[t / 3] || (hidden[idx[t]] && hidden[idx[t + 1]] && hidden[idx[t + 2]])) continue;
            for (int k = 0; k < 3; ++k) {
                const uint32_t v = idx[t + size_t(k)];
                if (remap[v] == UINT32_MAX) {
                    remap[v] = uint32_t(md.vertices.size());
                    const Vec3 p = pos[v], n = normalize(gradient(p, normalStep));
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
                    float u = own ? dot(rel, own->ax) / std::max(own->r.x, 1e-3f) : 0.0f;
                    float v2 = own ? dot(rel, own->ay) / std::max(own->r.y, 1e-3f) : 0.0f;
                    if (L.flow.on) L.flow.uv(p, u, v2);
                    const float ao = 1.0f - 0.85f * occ / 4.0f;
                    md.vertex(p, n, u, v2, uint8_t(L.slot), 0, 0, grownFacialHair ? std::max(ao, FACIAL_HAIR_LEAST_AO) : ao);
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
        if (isScalpHair(L)) dropMinorPieces(md, STRAY_HAIR_SHARE);
        if (L.flow.on) unwrapHairSeam(md);
    }
}

void appendMesh(MeshData& dst, MeshData&& src) {
    const auto base = uint32_t(dst.vertices.size());
    dst.vertices.insert(dst.vertices.end(), src.vertices.begin(), src.vertices.end());
    dst.skin.insert(dst.skin.end(), src.skin.begin(), src.skin.end());
    for (uint32_t i : src.indices) dst.indices.push_back(base + i);
}

int charSlotForMaterial(const std::string& name) {
    std::string low = name;
    for (char& ch : low) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    if (low.find("hair") != std::string::npos) return HAIR;
    if (low.find("cloth2") != std::string::npos) return CLOTH2;
    if (low.find("cloth") != std::string::npos) return CLOTH;
    if (low.find("leather") != std::string::npos) return LEATHER;
    if (low.find("trim") != std::string::npos || low.find("brass") != std::string::npos || low.find("gold") != std::string::npos) return TRIM;
    if (low.find("glow") != std::string::npos || low.find("aether") != std::string::npos || low.find("ember") != std::string::npos) return GLOW;
    return METAL;
}

const char* heroGlbPath(const Appearance& a) {
    if (a.species != Species::Human) return nullptr;
    for (int i = 0; i < P_COUNT; ++i)
        if (a.prosthetics[i] != 0) return nullptr;
    struct HeroSig {
        const char* path;
        std::array<uint8_t, EQ_ARMOUR_SLOTS> items;
        bool fem;
    };
    static const std::array<HeroSig, 8> sigs = [] {
        constexpr std::pair<Archetype, const char*> defs[8] = {
            {Archetype::Hero, "models/characters/schuetze_m.glb"},
            {Archetype::Vanguard, "models/characters/bollwerk_m.glb"},
            {Archetype::Mender, "models/characters/feldscher_f.glb"},
            {Archetype::Striker, "models/characters/klinge_f.glb"},
            {Archetype::Gunslinger, "models/characters/schuetze_f.glb"},
            {Archetype::Shieldmaiden, "models/characters/bollwerk_f.glb"},
            {Archetype::Surgeon, "models/characters/feldscher_m.glb"},
            {Archetype::Reaver, "models/characters/klinge_m.glb"},
        };
        std::array<HeroSig, 8> out{};
        for (size_t k = 0; k < 8; ++k) {
            const Appearance ap = archetypeAppearance(defs[k].first);
            out[k].path = defs[k].second;
            for (int e = 0; e < EQ_ARMOUR_SLOTS; ++e) out[k].items[size_t(e)] = ap.equipment[size_t(e)];
            out[k].fem = ap.s(SL_BUILD) >= 0.5f;
        }
        return out;
    }();
    const bool fem = a.s(SL_BUILD) >= 0.5f;
    for (const HeroSig& s : sigs) {
        if (s.fem != fem) continue;
        bool match = true;
        for (int e = 0; e < EQ_ARMOUR_SLOTS && match; ++e)
            if (a.equipment[size_t(e)] != s.items[size_t(e)]) match = false;
        if (match) return s.path;
    }
    return nullptr;
}

const std::vector<mm::GlbPrimitive>& cachedHeroGlb(const char* relPath) {
    static std::mutex mu;
    static std::unordered_map<std::string, std::vector<mm::GlbPrimitive>> cache;
    std::lock_guard<std::mutex> lock(mu);
    auto it = cache.find(relPath);
    if (it != cache.end()) return it->second;
    std::vector<mm::GlbPrimitive> prims;
    const std::string full = resolveAssetPath(relPath);
    if (!full.empty()) mm::loadGlbPrimitives(full, prims);
    return cache.emplace(relPath, std::move(prims)).first->second;
}

constexpr uint8_t HAIR_STRIP_MARK = 255;
constexpr float STRIP_VOLUME_SHARE = 0.90f;
constexpr float HAIR_VOLUME_SHARE = 0.35f, HAIR_LOCK_OCCLUSION = 0.7f;
constexpr float TAIL_STARTS_BEHIND_HEAD = 0.115f, TAIL_AXIS_BEHIND_HEAD = 0.165f;

/** Lights a hairstyle as one volume: lock normals lean towards the shape of the head, or of the tail behind it. */
Vec3 combedNormal(Vec3 lockNormal, Vec3 fromHeadCentre, float volumeShare) {
    const bool onTail = fromHeadCentre.z < -TAIL_STARTS_BEHIND_HEAD;
    const Vec3 outward = onTail ? Vec3{fromHeadCentre.x, 0.0f, fromHeadCentre.z + TAIL_AXIS_BEHIND_HEAD} : fromHeadCentre;
    if (dot(outward, outward) < 1e-8f) return lockNormal;
    return normalize(normalize(outward) * volumeShare + lockNormal * (1.0f - volumeShare));
}

uint8_t heroPieceTag(int slot, uint8_t bone, Vec3 p0) {
    if (slot == HAIR) return 0;
    const HumanoidRig& r = humanoidRig();
    if (int(bone) == r.head || int(bone) == r.neck) return pieceTag(EQ_HEAD);
    if (int(bone) == r.upperArm[0] || int(bone) == r.upperArm[1] || int(bone) == r.shoulder[0] || int(bone) == r.shoulder[1])
        return pieceTag(EQ_SHOULDERS);
    if (int(bone) == r.shin[0] || int(bone) == r.shin[1] || int(bone) == r.foot[0] || int(bone) == r.foot[1])
        return pieceTag(EQ_SHOES);
    if (int(bone) == r.thigh[0] || int(bone) == r.thigh[1] || (int(bone) == r.pelvis && p0.y < 1.03f && p0.z > -0.15f && p0.z < 0.15f))
        return pieceTag(EQ_TROUSERS);
    if ((int(bone) == r.chest || int(bone) == r.spine) && p0.z < -0.118f) return pieceTag(EQ_BACKPACK);
    return pieceTag(EQ_TOP);
}

MeshData simplifyWeldedLod(const MeshData& src, float maxError, size_t target) {
    if (src.indices.empty() || src.indices.size() / 3 <= target) return src;
    auto clusterAt = [&](float cell) -> MeshData {
        std::map<std::tuple<int, int, int>, uint32_t> cells;
        std::vector<uint32_t> toDense(src.vertices.size(), UINT32_MAX);
        std::vector<uint32_t> denseToOrig;
        std::vector<Vec3> wpos;
        for (size_t i = 0; i < src.vertices.size(); ++i) {
            const MeshVertex& v = src.vertices[i];
            const std::tuple<int, int, int> key{
                int(std::floor(v.px / cell)),
                int(std::floor(v.py / cell)),
                int(std::floor(v.pz / cell)),
            };
            auto [it, ins] = cells.emplace(key, uint32_t(wpos.size()));
            if (ins) {
                denseToOrig.push_back(uint32_t(i));
                wpos.push_back({v.px, v.py, v.pz});
            }
            toDense[i] = it->second;
        }
        std::vector<uint32_t> widx;
        widx.reserve(src.indices.size());
        std::set<std::tuple<uint32_t, uint32_t, uint32_t>> seenTris;
        for (size_t t = 0; t + 2 < src.indices.size(); t += 3) {
            const uint32_t a = toDense[src.indices[t]];
            const uint32_t b = toDense[src.indices[t + 1]];
            const uint32_t c = toDense[src.indices[t + 2]];
            if (a == b || b == c || c == a) continue;
            uint32_t u[3] = {a, b, c};
            std::sort(u, u + 3);
            if (seenTris.emplace(u[0], u[1], u[2]).second) widx.insert(widx.end(), {a, b, c});
        }
        if (widx.empty()) return {};
        std::vector<uint32_t> origin(wpos.size());
        std::iota(origin.begin(), origin.end(), 0u);
        if (widx.size() / 3 > target) mm::simplifyMesh(wpos, widx, maxError, target, &origin);
        MeshData out;
        std::vector<uint32_t> used(wpos.size(), UINT32_MAX);
        out.indices.reserve(widx.size());
        for (uint32_t wi : widx) {
            uint32_t& dstIdx = used[wi];
            if (dstIdx == UINT32_MAX) {
                dstIdx = uint32_t(out.vertices.size());
                const uint32_t origIdx = denseToOrig[origin[wi]];
                MeshVertex mv = src.vertices[origIdx];
                mv.px = wpos[wi].x;
                mv.py = wpos[wi].y;
                mv.pz = wpos[wi].z;
                out.vertices.push_back(mv);
                if (!src.skin.empty()) out.skin.push_back(src.skin[origIdx]);
            }
            out.indices.push_back(dstIdx);
        }
        return out;
    };
    MeshData out = clusterAt(0.0005f);
    if (out.indices.size() / 3 > target) {
        for (float cell : {0.015f, 0.025f, 0.038f, 0.055f, 0.080f, 0.115f, 0.160f}) {
            if (out.indices.size() / 3 <= target) break;
            MeshData next = clusterAt(cell);
            if (!next.indices.empty()) out = std::move(next);
        }
    }
    return out;
}

constexpr float OPEN_COLLAR_VIEW_SLOPE = 1.2f;
constexpr float GARMENT_COVER_DISTANCE = 0.048f;

void cullOccludedSkin(const std::vector<const MeshData*>& occluders, MeshData& skinMesh, float maxDistance = GARMENT_COVER_DISTANCE, float minY = -1e9f,
                      float openCollarY = 1e9f) {
    if (skinMesh.indices.empty()) return;
    struct OcclTri {
        Vec3 a, e1, e2, n;
    };
    std::vector<OcclTri> tris;
    Vec3 bLo{1e9f, 1e9f, 1e9f}, bHi{-1e9f, -1e9f, -1e9f};
    for (const MeshData* occluder : occluders) {
        const MeshData& md = *occluder;
        for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
            const MeshVertex& va = md.vertices[md.indices[t]];
            const MeshVertex& vb = md.vertices[md.indices[t + 1]];
            const MeshVertex& vc = md.vertices[md.indices[t + 2]];
            const Vec3 a{va.px, va.py, va.pz}, b{vb.px, vb.py, vb.pz}, c{vc.px, vc.py, vc.pz};
            const Vec3 cr = cross(b - a, c - a);
            const float cl = length(cr);
            if (cl < 1e-9f) continue;
            tris.push_back({a, b - a, c - a, cr / cl});
            for (const Vec3& q : {a, b, c}) {
                bLo = {std::min(bLo.x, q.x), std::min(bLo.y, q.y), std::min(bLo.z, q.z)};
                bHi = {std::max(bHi.x, q.x), std::max(bHi.y, q.y), std::max(bHi.z, q.z)};
            }
        }
    }
    if (tris.empty()) return;
    constexpr float CELL = 0.06f;
    bLo -= Vec3{CELL, CELL, CELL};
    bHi += Vec3{CELL, CELL, CELL};
    const int nx = std::clamp(int(std::ceil((bHi.x - bLo.x) / CELL)), 1, 48);
    const int ny = std::clamp(int(std::ceil((bHi.y - bLo.y) / CELL)), 1, 64);
    const int nz = std::clamp(int(std::ceil((bHi.z - bLo.z) / CELL)), 1, 48);
    std::vector<std::vector<uint32_t>> grid(size_t(nx) * size_t(ny) * size_t(nz));
    auto cellX = [&](float x) { return std::clamp(int(std::floor((x - bLo.x) / CELL)), 0, nx - 1); };
    auto cellY = [&](float y) { return std::clamp(int(std::floor((y - bLo.y) / CELL)), 0, ny - 1); };
    auto cellZ = [&](float z) { return std::clamp(int(std::floor((z - bLo.z) / CELL)), 0, nz - 1); };
    for (uint32_t ti = 0; ti < uint32_t(tris.size()); ++ti) {
        const OcclTri& tr = tris[ti];
        const Vec3 b = tr.a + tr.e1, c = tr.a + tr.e2;
        const int x0 = cellX(std::min({tr.a.x, b.x, c.x})), x1 = cellX(std::max({tr.a.x, b.x, c.x}));
        const int y0 = cellY(std::min({tr.a.y, b.y, c.y})), y1 = cellY(std::max({tr.a.y, b.y, c.y}));
        const int z0 = cellZ(std::min({tr.a.z, b.z, c.z})), z1 = cellZ(std::max({tr.a.z, b.z, c.z}));
        for (int z = z0; z <= z1; ++z)
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                    grid[(size_t(z) * size_t(ny) + size_t(y)) * size_t(nx) + size_t(x)].push_back(ti);
    }
    auto hitTri = [maxDistance](const OcclTri& tr, const Vec3& orig, const Vec3& dir) {
        if (dot(tr.n, dir) < 0.10f) return false;
        const Vec3 pvec = cross(dir, tr.e2);
        const float det = dot(tr.e1, pvec);
        if (std::abs(det) < 1e-8f) return false;
        const float inv = 1.0f / det;
        const Vec3 tvec = orig - tr.a;
        const float u = dot(tvec, pvec) * inv;
        if (u < -0.02f || u > 1.02f) return false;
        const Vec3 qvec = cross(tvec, tr.e1);
        const float v = dot(dir, qvec) * inv;
        if (v < -0.02f || u + v > 1.02f) return false;
        const float t = dot(tr.e2, qvec) * inv;
        return t >= 0.0f && t <= maxDistance;
    };
    std::vector<uint8_t> hidden(skinMesh.vertices.size(), 0);
    std::vector<uint32_t> seenStamp(tris.size(), 0);
    uint32_t stamp = 0;
    const float rayReach = std::max(0.0f, maxDistance - 0.006f);
    auto covered = [&](const Vec3& orig, const Vec3& dir) {
        const Vec3 endp = orig + dir * (rayReach + 0.006f);
        const int x0 = cellX(std::min(orig.x, endp.x)), x1 = cellX(std::max(orig.x, endp.x));
        const int y0 = cellY(std::min(orig.y, endp.y)), y1 = cellY(std::max(orig.y, endp.y));
        const int z0 = cellZ(std::min(orig.z, endp.z)), z1 = cellZ(std::max(orig.z, endp.z));
        ++stamp;
        for (int z = z0; z <= z1; ++z)
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                    for (uint32_t ti : grid[(size_t(z) * size_t(ny) + size_t(y)) * size_t(nx) + size_t(x)]) {
                        if (seenStamp[ti] == stamp) continue;
                        seenStamp[ti] = stamp;
                        if (hitTri(tris[ti], orig, dir)) return true;
                    }
        return false;
    };
    for (size_t i = 0; i < skinMesh.vertices.size(); ++i) {
        const MeshVertex& sv = skinMesh.vertices[i];
        const Vec3 p{sv.px, sv.py, sv.pz};
        if (p.y < minY) continue;
        const Vec3 n = unpackNormal10(sv.normal);
        const Vec3 orig = p - n * 0.006f;
        if (!covered(orig, n)) continue;
        const bool visibleFromAbove = p.y > openCollarY && !covered(orig, normalize(n + Vec3{0.0f, OPEN_COLLAR_VIEW_SLOPE, 0.0f}));
        hidden[i] = !visibleFromAbove;
    }
    std::vector<uint32_t> kept;
    kept.reserve(skinMesh.indices.size());
    for (size_t t = 0; t + 2 < skinMesh.indices.size(); t += 3) {
        const uint32_t a = skinMesh.indices[t], b = skinMesh.indices[t + 1], c = skinMesh.indices[t + 2];
        if (hidden[a] && hidden[b] && hidden[c]) continue;
        kept.push_back(a);
        kept.push_back(b);
        kept.push_back(c);
    }
    skinMesh.indices = std::move(kept);
}

void cullSkinUnderModelledHeadwear(const Sculptor& S, MeshData& skinMesh) {
    const ItemInfo& head = itemInfo(S.look.equipment[EQ_HEAD]);
    if (!head.id) return;
    const Headwear piece = Headwear(head.piece);
    const bool isHood = piece == Headwear::Hood;
    const bool isHat = piece == Headwear::GunnerHat || piece == Headwear::WideHat || piece == Headwear::TopHat || piece == Headwear::Bowler ||
                       piece == Headwear::FlatCap;
    if (!isHood && !isHat) return;
    std::vector<MeshData> built;
    for (const Sculptor::Modelled& part : S.modelled)
        if (part.equip == EQ_HEAD && !part.soup.idx.empty()) built.push_back(mm::hs::toMesh(part.soup, part.crease));
    if (built.empty()) return;
    std::vector<const MeshData*> occluders;
    occluders.reserve(built.size());
    for (const MeshData& md : built) occluders.push_back(&md);
    const float maxDistance = isHood ? 0.07f : 0.22f;
    const float minY = S.P(S.r.head, {0, isHood ? -0.02f : 0.155f, 0}).y;
    cullOccludedSkin(occluders, skinMesh, maxDistance, minY);
}

struct WornHeadgear {
    HeadgearFit fit;
    DirectionalDepth cover;
    bool closed;
};

/** Goggles, circlets and masks sit on the hair or the face: only what goes over the hair is pulled tight. */
bool goesOverTheHair(const Sculptor& S) {
    if (relicIn(S.look, EQ_HEAD)) return !wearsRelicCrown(S.look);
    switch (Headwear(itemInfo(S.look.equipment[EQ_HEAD]).piece)) {
        case Headwear::None:
        case Headwear::Goggles:
        case Headwear::Circlet:
        case Headwear::Respirator:
        case Headwear::HalfMask: return false;
        default: return true;
    }
}

std::optional<DirectionalDepth> maskOnTheFace(const Sculptor& S, const std::vector<LayerMeshes>& layers) {
    if (!S.carvedHead || !S.faceMasked) return std::nullopt;
    DirectionalDepth mask(carvedSkull(S).middle());
    for (size_t i = 0; i < layers.size(); ++i)
        if (S.layers[i].equip == EQ_HEAD && !S.layers[i].proxy) mask.add(layers[i].front());
    return mask;
}

DirectionalDepth depthOf(const std::vector<MeshData>& pieces, Vec3 middle) {
    DirectionalDepth depth(middle);
    for (const MeshData& piece : pieces) depth.add(piece);
    return depth;
}

std::optional<WornHeadgear> coveringHeadgear(const Sculptor& S) {
    if (!S.carvedHead || !goesOverTheHair(S)) return std::nullopt;
    std::vector<MeshData> pieces;
    for (const Sculptor::Modelled& part : S.modelled) {
        if (part.equip != EQ_HEAD || part.bone != S.r.head || part.soup.idx.empty()) continue;
        pieces.push_back(mm::hs::toMesh(part.soup, part.crease));
    }
    if (pieces.empty()) return std::nullopt;
    const DirectionalDepth skull = carvedSkull(S);
    const bool closed = closesTheFace(depthOf(pieces, skull.middle()));
    if (!closed)
        for (MeshData& piece : pieces) deepenHeadgear(S, piece);
    const DirectionalDepth loose = depthOf(pieces, skull.middle());
    DirectionalDepth cover(skull.middle());
    const HeadgearFit fit = closed ? inPlaceOfTheHead(skull, loose) : tightenedOnto(skull, loose);
    for (MeshData& piece : pieces) {
        fit.apply(piece);
        cover.add(piece);
    }
    return WornHeadgear{fit, cover, closed};
}

bool appendHeroGlbOutfit(const Sculptor& S, const char* relPath, CharacterModel& m) {
    const std::vector<mm::GlbPrimitive>& prims = cachedHeroGlb(relPath);
    if (prims.empty()) return false;
    const std::vector<Mat4>& invBind = characterInverseBind();
    const size_t nBones = std::min(S.B.size(), invBind.size());
    std::vector<Mat4> delta(nBones);
    for (size_t b = 0; b < nBones; ++b) delta[b] = S.B[b] * invBind[b];

    for (const mm::GlbPrimitive& prim : prims) {
        if (prim.mesh.indices.empty()) continue;
        const int slot = charSlotForMaterial(prim.materialName);
        MeshData md;
        md.vertices.resize(prim.mesh.vertices.size());
        md.skin.resize(prim.mesh.vertices.size());
        md.indices = prim.mesh.indices;
        const bool hasSkin = prim.mesh.skin.size() == prim.mesh.vertices.size();
        for (size_t i = 0; i < prim.mesh.vertices.size(); ++i) {
            const MeshVertex& sv = prim.mesh.vertices[i];
            SkinInfluence sk = hasSkin ? prim.mesh.skin[i] : SkinInfluence{ {0, 0, 0, 0}, {255, 0, 0, 0} };
            Vec3 wp{}, wn{};
            const Vec3 p0{sv.px, sv.py, sv.pz};
            const Vec3 n0 = unpackNormal10(sv.normal);
            int wsum = 0;
            for (int k = 0; k < 4; ++k) {
                if (sk.bone[k] >= nBones) {
                    sk.bone[k] = 0;
                    sk.weight[k] = 0;
                }
                wsum += sk.weight[k];
                if (sk.weight[k] == 0) continue;
                const float w = float(sk.weight[k]) / 255.0f;
                wp += delta[sk.bone[k]].transformPoint(p0) * w;
                wn += delta[sk.bone[k]].transformDir(n0) * w;
            }
            if (wsum == 0) {
                sk.bone[0] = 0;
                sk.weight[0] = 255;
                wp = delta[0].transformPoint(p0);
                wn = delta[0].transformDir(n0);
            } else if (wsum != 255) {
                sk.weight[0] = uint8_t(std::clamp(int(sk.weight[0]) + (255 - wsum), 0, 255));
            }
            if (S.mh && int(sk.bone[0]) == S.r.head && sk.weight[0] >= 180) {
                const Vec3 hl = invBind[size_t(S.r.head)].transformPoint(p0);
                const Vec3 hp = S.P(S.r.head, hl);
                const float wh = float(sk.weight[0]) / 255.0f;
                Vec3 blendOther{};
                for (int k = 1; k < 4; ++k) {
                    if (sk.weight[k] == 0) continue;
                    blendOther += delta[sk.bone[k]].transformPoint(p0) * (float(sk.weight[k]) / 255.0f);
                }
                wp = hp * wh + (wh < 0.999f ? blendOther : Vec3{});
            }
            const float nlen = length(wn);
            wn = nlen > 1e-5f ? wn / nlen : Vec3{0.0f, 1.0f, 0.0f};
            if (S.mh && int(sk.bone[0]) != S.r.head) {
                auto sampleField = [&](const Vec3& q) { return S.mh->field.sample(q, 0xffffffffu, 1.0f); };
                auto fieldGrad = [&](const Vec3& q) {
                    constexpr float E = 0.004f;
                    const Vec3 g{
                        sampleField(q + Vec3{E, 0.0f, 0.0f}) - sampleField(q - Vec3{E, 0.0f, 0.0f}),
                        sampleField(q + Vec3{0.0f, E, 0.0f}) - sampleField(q - Vec3{0.0f, E, 0.0f}),
                        sampleField(q + Vec3{0.0f, 0.0f, E}) - sampleField(q - Vec3{0.0f, 0.0f, E}),
                    };
                    const float gl = length(g);
                    return gl > 1e-4f ? g / gl : Vec3{};
                };
                const int b0 = int(sk.bone[0]);
                const bool torsoBone = (b0 == S.r.pelvis || b0 == S.r.spine || b0 == S.r.chest || b0 == S.r.neck);
                if (torsoBone && slot != HAIR) {
                    const Vec3 rad{wp.x, 0.0f, wp.z - 0.01f};
                    const float rl = length(rad);
                    const Vec3 radDir = rl > 1e-4f ? rad / rl : Vec3{0.0f, 0.0f, 1.0f};
                    const float orient = dot(wn, radDir);
                    const float target = orient < -0.15f ? 0.004f : 0.015f;
                    for (int it = 0; it < 5; ++it) {
                        const float d = sampleField(wp);
                        if (d >= target) break;
                        wp += radDir * std::min(0.035f, target - d);
                    }
                } else {
                    const Vec3 g0 = fieldGrad(wp);
                    const float orient = length(g0) > 0.5f ? dot(wn, g0) : 1.0f;
                    const float target = slot == HAIR ? 0.003f : (orient < -0.15f ? 0.004f : 0.015f);
                    if (slot != HAIR || orient > 0.0f) {
                        for (int it = 0; it < 4; ++it) {
                            const float d = sampleField(wp);
                            if (d >= target) break;
                            const Vec3 g = fieldGrad(wp);
                            const Vec3 pushDir = length(g) > 0.5f ? g : (orient < -0.15f ? -wn : wn);
                            wp += pushDir * std::min(0.05f, target - d);
                        }
                    }
                }
            }
            MeshVertex& dv = md.vertices[i];
            dv.px = wp.x;
            dv.py = wp.y;
            dv.pz = wp.z;
            dv.normal = packNormal(wn);
            dv.u = sv.u;
            dv.v = sv.v;
            dv.ao = sv.a;
            dv.r = 0;
            dv.g = heroPieceTag(slot, sk.bone[0], p0);
            dv.b = 0;
            dv.a = 255;
            md.skin[i] = sk;
        }
        appendMesh(m.lods[0].slots[size_t(slot)], MeshData(md));
        if (m.lodCount > 1)
            appendMesh(m.lods[1].slots[size_t(slot)], simplifyMakeHuman(md, slot == HAIR ? 0.0022f : 0.0038f));
        if (m.lodCount > 2) {
            if (slot == GLOW) appendMesh(m.lods[2].slots[size_t(slot)], simplifyWeldedLod(md, 0.10f, 24));
            else if (slot == HAIR) appendMesh(m.lods[2].slots[size_t(slot)], simplifyWeldedLod(md, 0.08f, 120));
            else {
                MeshData low = md;
                dropSmallPieces(low, 0.14f);
                if (low.indices.empty()) low = md;
                appendMesh(m.lods[2].slots[size_t(slot)], simplifyWeldedLod(low, 0.25f, 180));
            }
        }
    }
    if (m.lodCount > 2) {
        if (!m.lods[2].slots[size_t(HAIR)].indices.empty())
            m.lods[2].slots[size_t(HAIR)] = simplifyWeldedLod(m.lods[2].slots[size_t(HAIR)], 0.06f, 120);
        if (!m.lods[2].slots[size_t(GLOW)].indices.empty())
            m.lods[2].slots[size_t(GLOW)] = simplifyWeldedLod(m.lods[2].slots[size_t(GLOW)], 0.08f, 32);
    }
    return true;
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
        case Archetype::Wanderer: return "Ronin";
        case Archetype::Duellist: return "Ronin-Schwertmeisterin";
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
constexpr int GLOW_AMBER = 0;
constexpr int GLOW_AETHER = 3;
constexpr int WORN_STEEL = 6;
constexpr int BURGUNDY_CLOTH = 17, STRAP_BROWN = 18, CREAM_CLOTH = 19, CHARCOAL_CLOTH = 20, RAGGED_GREY_CLOTH = 26, ROBE_CLOTH = 14;
constexpr int FURNACE_RED_EYES = 9;
constexpr int DARK_STEEL = 11, BRIGHT_STEEL = 2, INDIGO_LACQUER = 12, PLUM_LEATHER = 10;
constexpr int DARK_LEATHER = 8;
constexpr int NATURAL_ROSE_LIPS = 1;
constexpr int UMBER_HAIR = 21;

struct FaceSliderValue {
    Slider slider;
    float value;
};

constexpr FaceSliderValue SCHUETZE_FACE[] = {
    {SL_FACE_WIDTH, 0.45f}, {SL_FOREHEAD, 0.52f}, {SL_JAW, 0.50f}, {SL_JAW_TAPER, 0.70f},
    {SL_CHIN_LENGTH, 0.50f}, {SL_CHIN_JUT, 0.58f}, {SL_CHEEKS, 0.44f}, {SL_CHEEKBONES, 0.60f},
    {SL_JOWL_SLIM, 0.58f}, {SL_BROWS, 0.62f}, {SL_BROW_LEVEL, 0.36f}, {SL_BROW_HEIGHT, 0.38f},
    {SL_BROW_DEPTH, 0.54f}, {SL_EYE_SIZE, 0.84f}, {SL_EYE_SPACING, 0.62f}, {SL_EYE_HEIGHT, 0.54f},
    {SL_EYE_DEPTH, 0.42f}, {SL_EYE_OPEN, 0.40f}, {SL_EYE_TILT, 0.74f}, {SL_NOSE_LENGTH, 0.34f},
    {SL_NOSE_WIDTH, 0.20f}, {SL_NOSE_BRIDGE, 0.56f}, {SL_NOSE_TIP, 0.58f}, {SL_MOUTH_WIDTH, 0.46f},
    {SL_MOUTH_HEIGHT, 0.60f}, {SL_LIP_UPPER, 0.24f}, {SL_LIP_LOWER, 0.32f}, {SL_UPPER_LIP_HEIGHT, 0.40f},
    {SL_BROW_SOFTNESS, 0.66f}, {SL_EYE_SHADOW, 0.40f},
};

constexpr FaceSliderValue SCHUETZIN_FACE[] = {
    {SL_FACE_WIDTH, 0.56f}, {SL_FOREHEAD, 0.49f}, {SL_JAW, 0.62f}, {SL_JAW_TAPER, 0.50f},
    {SL_CHIN_LENGTH, 0.52f}, {SL_CHIN_JUT, 0.56f}, {SL_CHEEKBONES, 0.60f}, {SL_CHEEKS, 0.50f},
    {SL_JOWL_SLIM, 0.58f}, {SL_BROWS, 0.78f}, {SL_BROW_LEVEL, 0.36f}, {SL_LASHES, 0.35f},
    {SL_EYE_SIZE, 0.96f}, {SL_EYE_SPACING, 0.70f}, {SL_EYE_HEIGHT, 0.52f}, {SL_EYE_DEPTH, 0.40f},
    {SL_EYE_OPEN, 0.60f}, {SL_EYE_TILT, 0.62f}, {SL_NOSE_LENGTH, 0.38f}, {SL_NOSE_WIDTH, 0.32f},
    {SL_NOSE_BRIDGE, 0.52f}, {SL_NOSE_TIP, 0.60f}, {SL_MOUTH_WIDTH, 0.52f}, {SL_MOUTH_HEIGHT, 0.52f},
    {SL_LIP_UPPER, 0.30f}, {SL_LIP_LOWER, 0.40f}, {SL_UPPER_LIP_HEIGHT, 0.36f}, {SL_BROW_SOFTNESS, 0.54f},
    {SL_EYE_SHADOW, 0.60f},
};

constexpr FaceSliderValue BOLLWERK_MAN_TRAITS[] = {
    {SL_FACE_WIDTH, 0.62f}, {SL_JAW, 0.70f}, {SL_JAW_TAPER, 0.48f}, {SL_CHIN_JUT, 0.66f},
    {SL_BROWS, 0.76f}, {SL_BROW_HEIGHT, 0.30f}, {SL_BROW_DEPTH, 0.72f}, {SL_EYE_SIZE, 0.70f},
    {SL_EYE_OPEN, 0.32f}, {SL_NOSE_WIDTH, 0.40f}, {SL_NOSE_BRIDGE, 0.70f}, {SL_NOSE_LENGTH, 0.42f},
    {SL_JOWL_SLIM, 0.44f},
};

constexpr FaceSliderValue FELDSCHER_MAN_TRAITS[] = {
    {SL_FACE_WIDTH, 0.40f}, {SL_FOREHEAD, 0.60f}, {SL_JAW, 0.44f}, {SL_CHIN_LENGTH, 0.60f},
    {SL_CHEEKBONES, 0.70f}, {SL_CHEEKS, 0.34f}, {SL_BROW_LEVEL, 0.50f}, {SL_BROW_HEIGHT, 0.48f},
    {SL_EYE_TILT, 0.52f}, {SL_EYE_OPEN, 0.48f}, {SL_NOSE_LENGTH, 0.50f}, {SL_NOSE_BRIDGE, 0.66f},
    {SL_NOSE_TIP, 0.46f}, {SL_MOUTH_WIDTH, 0.40f},
};

constexpr FaceSliderValue KLINGE_MAN_TRAITS[] = {
    {SL_FACE_WIDTH, 0.36f}, {SL_JAW, 0.42f}, {SL_JAW_TAPER, 0.86f}, {SL_CHIN_LENGTH, 0.46f},
    {SL_CHEEKBONES, 0.80f}, {SL_CHEEKS, 0.28f}, {SL_BROW_LEVEL, 0.24f}, {SL_BROW_HEIGHT, 0.30f},
    {SL_EYE_OPEN, 0.28f}, {SL_EYE_TILT, 0.90f}, {SL_NOSE_WIDTH, 0.14f}, {SL_NOSE_LENGTH, 0.40f},
    {SL_LIP_UPPER, 0.18f}, {SL_LIP_LOWER, 0.24f},
};

constexpr FaceSliderValue BOLLWERK_WOMAN_TRAITS[] = {
    {SL_FACE_WIDTH, 0.52f}, {SL_JAW, 0.42f}, {SL_JAW_TAPER, 0.62f}, {SL_CHIN_JUT, 0.62f},
    {SL_CHEEKBONES, 0.66f}, {SL_BROWS, 0.66f}, {SL_BROW_LEVEL, 0.36f}, {SL_BROW_HEIGHT, 0.36f},
    {SL_EYE_SIZE, 0.76f}, {SL_NOSE_BRIDGE, 0.62f}, {SL_NOSE_LENGTH, 0.44f}, {SL_MOUTH_WIDTH, 0.50f},
};

constexpr FaceSliderValue FELDSCHER_WOMAN_TRAITS[] = {
    {SL_FACE_WIDTH, 0.50f}, {SL_FOREHEAD, 0.56f}, {SL_JAW, 0.20f}, {SL_CHIN_LENGTH, 0.42f},
    {SL_CHEEKS, 0.64f}, {SL_BROW_LEVEL, 0.60f}, {SL_BROW_HEIGHT, 0.56f}, {SL_EYE_SIZE, 0.92f},
    {SL_EYE_OPEN, 0.46f}, {SL_EYE_TILT, 0.54f}, {SL_NOSE_LENGTH, 0.30f}, {SL_NOSE_TIP, 0.70f},
    {SL_MOUTH_WIDTH, 0.38f},
};

constexpr FaceSliderValue KLINGE_WOMAN_TRAITS[] = {
    {SL_FACE_WIDTH, 0.34f}, {SL_JAW, 0.22f}, {SL_JAW_TAPER, 0.90f}, {SL_CHIN_LENGTH, 0.56f},
    {SL_CHEEKBONES, 0.82f}, {SL_CHEEKS, 0.36f}, {SL_BROW_LEVEL, 0.30f}, {SL_BROW_HEIGHT, 0.44f},
    {SL_EYE_OPEN, 0.26f}, {SL_EYE_TILT, 0.92f}, {SL_NOSE_WIDTH, 0.16f}, {SL_NOSE_LENGTH, 0.44f},
    {SL_LIP_UPPER, 0.56f}, {SL_LIP_LOWER, 0.66f},
};

constexpr FaceSliderValue RONIN_MAN_TRAITS[] = {
    {SL_FACE_WIDTH, 0.42f}, {SL_JAW, 0.52f}, {SL_JAW_TAPER, 0.76f}, {SL_CHIN_LENGTH, 0.54f},
    {SL_CHEEKBONES, 0.74f}, {SL_CHEEKS, 0.34f}, {SL_BROW_LEVEL, 0.42f}, {SL_BROW_HEIGHT, 0.40f},
    {SL_EYE_OPEN, 0.34f}, {SL_EYE_TILT, 0.80f}, {SL_NOSE_WIDTH, 0.24f}, {SL_NOSE_LENGTH, 0.42f},
    {SL_MOUTH_WIDTH, 0.42f},
};

constexpr FaceSliderValue RONIN_WOMAN_TRAITS[] = {
    {SL_FACE_WIDTH, 0.44f}, {SL_JAW, 0.28f}, {SL_JAW_TAPER, 0.80f}, {SL_CHIN_LENGTH, 0.50f},
    {SL_CHEEKBONES, 0.76f}, {SL_CHEEKS, 0.42f}, {SL_BROW_LEVEL, 0.44f}, {SL_BROW_HEIGHT, 0.46f},
    {SL_EYE_OPEN, 0.36f}, {SL_EYE_TILT, 0.84f}, {SL_NOSE_WIDTH, 0.22f}, {SL_NOSE_LENGTH, 0.38f},
    {SL_LIP_UPPER, 0.44f}, {SL_LIP_LOWER, 0.52f},
};

template <size_t N>
void applyFace(Appearance& look, const FaceSliderValue (&face)[N]) {
    for (const FaceSliderValue& entry : face) look.set(entry.slider, entry.value);
}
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
        case Archetype::Hero:
            p.species = Species::Human;
            sl(SL_BUILD, 0.10f), sl(SL_MUSCLE, 0.60f), sl(SL_WEIGHT, 0.34f), sl(SL_HEIGHT, 0.80f), sl(SL_AGE, 0.18f), sl(SL_FACE_LENGTH, 0.58f);
            sl(SL_SHOULDERS, 0.82f), sl(SL_CHEST, 0.50f), sl(SL_WAIST, 0.46f), sl(SL_ARMS, 0.85f), sl(SL_LEGS, 0.60f), sl(SL_NECK, 0.9f), sl(SL_HEAD, 0.55f);
            applyFace(p, SCHUETZE_FACE);
            st(SC::Hair, int(Hair::Choppy));
            st(SC::FacialHair, int(FacialHair::Stubble));
            wear({IT_GUNNER_HAT, IT_MARKSMAN_COAT, IT_MARKSMAN_TROUSERS, IT_MARKSMAN_BOOTS, IT_MARKSMAN_PAULDRONS, IT_RIFLE});
            col(C_SKIN, 4), col(C_HAIR, UMBER_HAIR), col(C_EYES, ICE_BLUE_EYES), col(C_CLOTH, BURGUNDY_CLOTH), col(C_CLOTH2, STRAP_BROWN), col(C_LEATHER, DARK_LEATHER), col(C_METAL, WORN_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AETHER);
            break;
        case Archetype::Gunslinger:
            p.species = Species::Human;
            sl(SL_BUILD, 0.90f), sl(SL_MUSCLE, 0.60f), sl(SL_WEIGHT, 0.10f), sl(SL_HEIGHT, 0.55f), sl(SL_AGE, 0.18f);
            sl(SL_WAIST, 0.20f), sl(SL_HIPS, 0.70f);
            sl(SL_CHEST, 0.50f), sl(SL_LEGS, 0.85f), sl(SL_HEAD, 0.55f), sl(SL_ARMS, 0.43f), sl(SL_SHOULDERS, 0.35f);
            applyFace(p, SCHUETZIN_FACE);
            col(C_LIPS, 0);
            st(SC::Hair, int(Hair::Bob));
            wear({IT_GUNNER_HAT, IT_MARKSMAN_COAT, IT_MARKSMAN_TROUSERS, IT_MARKSMAN_BOOTS, IT_MARKSMAN_PAULDRONS, IT_RIFLE});
            col(C_SKIN, 4), col(C_HAIR, UMBER_HAIR), col(C_EYES, VIOLET_EYES), col(C_CLOTH, BURGUNDY_CLOTH), col(C_CLOTH2, STRAP_BROWN), col(C_LEATHER, DARK_LEATHER), col(C_METAL, WORN_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AETHER);
            break;
        case Archetype::Vanguard:
            p.species = Species::Human;
            sl(SL_BUILD, 0.08f), sl(SL_MUSCLE, 0.60f), sl(SL_WEIGHT, 0.38f), sl(SL_HEIGHT, 1.0f), sl(SL_SHOULDERS, 1.0f), sl(SL_CHEST, 0.50f), sl(SL_WAIST, 0.34f), sl(SL_LEGS, 0.60f), sl(SL_HEAD, 0.55f);
            applyFace(p, SCHUETZE_FACE);
            applyFace(p, BOLLWERK_MAN_TRAITS);
            st(SC::Hair, int(Hair::Choppy));
            st(SC::FacialHair, int(FacialHair::ShortBeard));
            wear({IT_VALKYRIE_CIRCLET, IT_BULWARK_COAT, IT_BULWARK_TROUSERS, IT_BULWARK_BOOTS, IT_BULWARK_PAULDRONS, IT_HAMMER, IT_TOWER_SHIELD});
            col(C_SKIN, 2), col(C_HAIR, 0), col(C_EYES, ICE_BLUE_EYES), col(C_CLOTH, CHARCOAL_CLOTH), col(C_CLOTH2, RAGGED_GREY_CLOTH), col(C_LEATHER, DARK_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AETHER);
            break;
        case Archetype::Shieldmaiden:
            p.species = Species::Human;
            sl(SL_BUILD, 0.88f), sl(SL_MUSCLE, 0.60f), sl(SL_WEIGHT, 0.14f), sl(SL_HEIGHT, 0.85f), sl(SL_SHOULDERS, 0.50f), sl(SL_ARMS, 0.44f), sl(SL_LEGS, 0.88f), sl(SL_HEAD, 0.55f), sl(SL_AGE, 0.18f);
            applyFace(p, SCHUETZIN_FACE);
            applyFace(p, BOLLWERK_WOMAN_TRAITS);
            sl(SL_NECK, 0.34f), sl(SL_WAIST, 0.22f), sl(SL_HIPS, 0.68f), sl(SL_CHEST, 0.50f);
            col(C_LIPS, NATURAL_ROSE_LIPS);
            st(SC::Hair, int(Hair::Tied));
            wear({IT_VALKYRIE_CIRCLET, IT_BULWARK_COAT, IT_BULWARK_TROUSERS, IT_BULWARK_BOOTS, IT_BULWARK_PAULDRONS, IT_HAMMER, IT_TOWER_SHIELD});
            col(C_SKIN, 1), col(C_HAIR, 2), col(C_EYES, VIOLET_EYES), col(C_CLOTH, CHARCOAL_CLOTH), col(C_CLOTH2, BURGUNDY_CLOTH), col(C_LEATHER, DARK_LEATHER), col(C_METAL, DARK_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AETHER);
            break;
        case Archetype::Mender:
            p.species = Species::Human;
            sl(SL_BUILD, 0.92f), sl(SL_WEIGHT, 0.08f), sl(SL_MUSCLE, 0.58f), sl(SL_HEIGHT, 0.5f), sl(SL_AGE, 0.18f);
            applyFace(p, SCHUETZIN_FACE);
            applyFace(p, FELDSCHER_WOMAN_TRAITS);
            sl(SL_NECK, 0.34f), sl(SL_WAIST, 0.20f), sl(SL_HIPS, 0.68f), sl(SL_CHEST, 0.50f), sl(SL_SHOULDERS, 0.36f), sl(SL_ARMS, 0.42f), sl(SL_LEGS, 0.88f), sl(SL_HEAD, 0.55f);
            col(C_LIPS, NATURAL_ROSE_LIPS);
            st(SC::Hair, int(Hair::Tied));
            wear({IT_GOGGLES, IT_MEDIC_COAT, IT_MEDIC_TROUSERS, IT_MEDIC_BOOTS, IT_MEDIC_PAULDRONS, IT_LANTERN_STAFF});
            col(C_SKIN, 1), col(C_HAIR, 2), col(C_EYES, EMERALD_EYES), col(C_CLOTH, CREAM_CLOTH), col(C_CLOTH2, BURGUNDY_CLOTH), col(C_LEATHER, DARK_LEATHER), col(C_METAL, WORN_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AETHER);
            break;
        case Archetype::Surgeon:
            p.species = Species::Human;
            sl(SL_BUILD, 0.08f), sl(SL_MUSCLE, 0.60f), sl(SL_WEIGHT, 0.3f), sl(SL_HEIGHT, 0.72f), sl(SL_SHOULDERS, 0.84f), sl(SL_CHEST, 0.50f), sl(SL_WAIST, 0.24f), sl(SL_ARMS, 0.78f), sl(SL_LEGS, 0.60f), sl(SL_HEAD, 0.55f), sl(SL_AGE, 0.18f);
            applyFace(p, SCHUETZE_FACE);
            applyFace(p, FELDSCHER_MAN_TRAITS);
            st(SC::Hair, int(Hair::Choppy));
            st(SC::FacialHair, int(FacialHair::ShortBeard));
            wear({IT_GOGGLES, IT_MEDIC_COAT, IT_MEDIC_TROUSERS, IT_MEDIC_BOOTS, IT_MEDIC_PAULDRONS, IT_LANTERN_STAFF});
            col(C_SKIN, 3), col(C_HAIR, 0), col(C_EYES, TURQUOISE_EYES), col(C_CLOTH, CREAM_CLOTH), col(C_CLOTH2, BURGUNDY_CLOTH), col(C_LEATHER, DARK_LEATHER), col(C_METAL, WORN_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AETHER);
            break;
        case Archetype::Striker:
            p.species = Species::Human;
            sl(SL_BUILD, 0.90f), sl(SL_MUSCLE, 0.60f), sl(SL_WEIGHT, 0.05f), sl(SL_HEIGHT, 0.55f);
            applyFace(p, SCHUETZIN_FACE);
            applyFace(p, KLINGE_WOMAN_TRAITS);
            sl(SL_NECK, 0.34f), sl(SL_WAIST, 0.22f), sl(SL_HIPS, 0.68f), sl(SL_CHEST, 0.50f), sl(SL_SHOULDERS, 0.38f), sl(SL_ARMS, 0.42f), sl(SL_LEGS, 0.90f), sl(SL_HEAD, 0.55f);
            col(C_LIPS, NATURAL_ROSE_LIPS);
            st(SC::Hair, int(Hair::Tied));
            wear({IT_HOOD, IT_SHADE_COAT, IT_SHADE_TROUSERS, IT_SHADE_BOOTS, IT_SHADE_PAULDRONS, IT_CLEAVER, IT_OFF_CLEAVER});
            col(C_SKIN, 2), col(C_HAIR, 0), col(C_EYES, ICE_BLUE_EYES), col(C_CLOTH, CHARCOAL_CLOTH), col(C_CLOTH2, BURGUNDY_CLOTH), col(C_LEATHER, DARK_LEATHER), col(C_METAL, BRIGHT_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AMBER);
            break;
        case Archetype::Reaver:
            p.species = Species::Human;
            sl(SL_BUILD, 0.06f), sl(SL_MUSCLE, 0.60f), sl(SL_WEIGHT, 0.2f), sl(SL_HEIGHT, 0.72f), sl(SL_SHOULDERS, 0.90f), sl(SL_CHEST, 0.50f), sl(SL_WAIST, 0.20f), sl(SL_ARMS, 0.82f), sl(SL_LEGS, 0.60f), sl(SL_HEAD, 0.55f), sl(SL_AGE, 0.18f);
            applyFace(p, SCHUETZE_FACE);
            applyFace(p, KLINGE_MAN_TRAITS);
            st(SC::Hair, int(Hair::Choppy));
            st(SC::FacialHair, int(FacialHair::Stubble));
            wear({IT_ASSASSIN_HOOD, IT_SHADE_COAT, IT_SHADE_TROUSERS, IT_SHADE_BOOTS, IT_SHADE_PAULDRONS, IT_CLEAVER, IT_OFF_CLEAVER});
            col(C_SKIN, 3), col(C_HAIR, 0), col(C_EYES, GOLDEN_EYES), col(C_CLOTH, CHARCOAL_CLOTH), col(C_CLOTH2, BURGUNDY_CLOTH), col(C_LEATHER, DARK_LEATHER), col(C_METAL, BRIGHT_STEEL), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AMBER);
            break;
        case Archetype::Wanderer:
            p.species = Species::Human;
            sl(SL_BUILD, 0.08f), sl(SL_MUSCLE, 0.62f), sl(SL_WEIGHT, 0.26f), sl(SL_HEIGHT, 0.82f), sl(SL_SHOULDERS, 0.88f), sl(SL_CHEST, 0.50f), sl(SL_WAIST, 0.28f), sl(SL_ARMS, 0.84f), sl(SL_LEGS, 0.60f), sl(SL_HEAD, 0.55f), sl(SL_AGE, 0.24f);
            applyFace(p, SCHUETZE_FACE);
            applyFace(p, RONIN_MAN_TRAITS);
            st(SC::Hair, int(Hair::Tied));
            st(SC::FacialHair, int(FacialHair::Stubble));
            wear({IT_SICKLE_HELM, IT_SICKLE_COAT, IT_SICKLE_TROUSERS, IT_SICKLE_BOOTS, IT_SICKLE_PAULDRONS, IT_GREAT_KATANA});
            col(C_SKIN, 3), col(C_HAIR, 0), col(C_EYES, VIOLET_EYES), col(C_CLOTH, BURGUNDY_CLOTH), col(C_CLOTH2, ROBE_CLOTH), col(C_LEATHER, PLUM_LEATHER), col(C_METAL, INDIGO_LACQUER), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AETHER);
            break;
        case Archetype::Duellist:
            p.species = Species::Human;
            sl(SL_BUILD, 0.90f), sl(SL_MUSCLE, 0.62f), sl(SL_WEIGHT, 0.08f), sl(SL_HEIGHT, 0.68f);
            applyFace(p, SCHUETZIN_FACE);
            applyFace(p, RONIN_WOMAN_TRAITS);
            sl(SL_NECK, 0.34f), sl(SL_WAIST, 0.22f), sl(SL_HIPS, 0.66f), sl(SL_CHEST, 0.50f), sl(SL_SHOULDERS, 0.42f), sl(SL_ARMS, 0.44f), sl(SL_LEGS, 0.90f), sl(SL_HEAD, 0.55f);
            col(C_LIPS, NATURAL_ROSE_LIPS);
            st(SC::Hair, int(Hair::Tied));
            wear({IT_SICKLE_HELM, IT_SICKLE_COAT, IT_SICKLE_TROUSERS, IT_SICKLE_BOOTS, IT_SICKLE_PAULDRONS, IT_GREAT_KATANA});
            col(C_SKIN, 2), col(C_HAIR, 0), col(C_EYES, ICE_BLUE_EYES), col(C_CLOTH, BURGUNDY_CLOTH), col(C_CLOTH2, ROBE_CLOTH), col(C_LEATHER, PLUM_LEATHER), col(C_METAL, INDIGO_LACQUER), col(C_TRIM, 0),
                col(C_GLOW, GLOW_AETHER);
            break;
        case Archetype::Scrapper:  // starved scavenger: rags, a crude piston arm, gas mask, glowing oculars
            p.species = Species::Human;
            sl(SL_BUILD, 0.12f), sl(SL_WEIGHT, 0.2f), sl(SL_MUSCLE, 0.45f), sl(SL_AGE, 0.18f), sl(SL_FACE_LENGTH, 0.58f), sl(SL_CHEEKS, 0.3f), sl(SL_JAW, 0.7f);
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
            col(C_SKIN, 1), col(C_METAL, 5), col(C_TRIM, 4), col(C_GLOW, 4), col(C_CLOTH, 10), col(C_EYES, FURNACE_RED_EYES);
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
bool staysOnTheHead(const Sculptor& S, const Sculptor::Modelled& part) { return S.carvedHead && part.handMade() && part.bone == S.r.head; }

const mm::hs::Soup& authoredModelledLod(const Sculptor::Modelled& part, int lod) {
    if (lod == 0 || !part.handMade()) return part.soup;
    return part.fartherLods[std::min(size_t(lod - 1), part.fartherLods.size() - 1)];
}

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

template <size_t N, typename T>
bool strictlyDescending(const std::array<T, N>& v) {
    return std::adjacent_find(v.begin(), v.end(), [](T nearer, T farther) { return nearer <= farther; }) == v.end();
}

template <size_t N, typename T>
bool nonIncreasing(const std::array<T, N>& v) {
    return std::adjacent_find(v.begin(), v.end(), [](T nearer, T farther) { return nearer < farther; }) == v.end();
}
}  // namespace

bool parseLodPixels(const std::string& s, CharacterLodPolicy& policy) {
    std::array<float, CHARACTER_LODS - 1> v{};
    if (!parseList(s, v) || !strictlyDescending(v)) return false;
    policy.pixels = v;
    return true;
}

bool parseLodTriangles(const std::string& s, CharacterLodPolicy& policy) {
    std::array<uint32_t, CHARACTER_LODS> v{};
    if (!parseList(s, v) || !nonIncreasing(v)) return false;
    policy.triangles = v;
    return true;
}

size_t CharacterLod::triangles() const {
    size_t n = 0;
    for (const MeshData& m : slots) n += m.indices.size() / 3;
    return n;
}

namespace {
constexpr float BIND_ARM_ANGLE = 0.42f;

void spreadLimbs(Pose& p, float upperArmAngle, float legAngle) {
    const HumanoidRig& r = humanoidRig();
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        p.rotation[size_t(r.upperArm[size_t(s)])] = Quat::axisAngle({0, 0, 1}, sx * upperArmAngle);
        p.rotation[size_t(r.thigh[size_t(s)])] = Quat::axisAngle({0, 0, 1}, sx * legAngle);
        p.rotation[size_t(r.foot[size_t(s)])] = Quat::axisAngle({0, 0, 1}, -sx * legAngle);
    }
}
}

Pose characterBindRotations() {
    Pose p(humanoidRig().skel.size());
    spreadLimbs(p, BIND_ARM_ANGLE, BIND_LEG_ANGLE);
    return p;
}

Pose characterTurnaroundPose(float upperArmAngle, float legAngle, const TurnaroundDetail& detail) {
    Pose p = characterBindRotations();
    spreadLimbs(p, upperArmAngle, legAngle);
    const HumanoidRig& r = humanoidRig();
    p.rotation[size_t(r.pelvis)] = Quat::axisAngle({1, 0, 0}, detail.lean) * p.rotation[size_t(r.pelvis)];
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        p.rotation[size_t(r.shoulder[size_t(s)])] = Quat::axisAngle({0, 0, 1}, sx * detail.shrug) * p.rotation[size_t(r.shoulder[size_t(s)])];
        Quat& upperArm = p.rotation[size_t(r.upperArm[size_t(s)])];
        upperArm = Quat::axisAngle({0, 0, 1}, -sx * detail.shrug) * Quat::axisAngle({0, 1, 0}, -sx * detail.armForward) * upperArm;
        p.rotation[size_t(r.foreArm[size_t(s)])] = Quat::axisAngle({1, 0, 0}, -detail.elbow);
    }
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

namespace {

using GarmentLods = std::array<std::vector<std::pair<int, MeshData>>, CHARACTER_LODS>;

GarmentLods fitGarments(const Sculptor& S, int lodCount) {
    GarmentLods out;
    if (!S.mh) return out;
    for (size_t slot = 0; slot < S.garments.size(); ++slot) {
        const GarmentAsset* g = S.garments[slot];
        if (!g) continue;
        const ItemInfo& item = equippedItem(S.look, EquipSlot(slot));
        const MaterialRoles roles{item.material, TRIM, LEATHER};
        for (int lod = 0; lod < lodCount; ++lod)
            for (auto& part : fitGarment(*g, lod, *S.mh, roles, pieceTag(int(slot)))) {
                if (slot == EQ_SHOES && S.carvedBody) leaveFeetBare(S, part.second);
                out[size_t(lod)].push_back(std::move(part));
            }
    }
    return out;
}

std::vector<const MeshData*> meshesOf(const std::vector<std::pair<int, MeshData>>& parts) {
    std::vector<const MeshData*> out;
    for (const auto& part : parts) out.push_back(&part.second);
    return out;
}

std::vector<const MeshData*> nearOutfit(const CharacterModel& m) {
    std::vector<const MeshData*> out;
    for (int s : {CLOTH, CLOTH2, LEATHER, METAL}) out.push_back(&m.lods[0].slots[size_t(s)]);
    return out;
}

void appendGarments(const std::vector<std::pair<int, MeshData>>& parts, CharacterLod& lod) {
    for (const auto& [slot, mesh] : parts) {
        MeshData copy = mesh;
        appendMesh(lod.slots[size_t(slot)], std::move(copy));
    }
}

void dropInsideClothes(const Sculptor& S, MeshData& mesh) {
    std::vector<uint8_t> inside(mesh.vertices.size());
    for (size_t i = 0; i < inside.size(); ++i) {
        const Vec3 p{mesh.vertices[i].px, mesh.vertices[i].py, mesh.vertices[i].pz};
        inside[i] = fieldAt(S.layers, p, nullptr, false) < 0.0f;
    }
    std::vector<uint32_t> kept;
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
        if (!inside[mesh.indices[t]] || !inside[mesh.indices[t + 1]] || !inside[mesh.indices[t + 2]]) kept.insert(kept.end(), {mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2]});
    mesh.indices = std::move(kept);
}

void appendCarvedBody(const Sculptor& S, const GarmentLods& garments, CharacterModel& m) {
    std::array<CharacterLod, CHARACTER_LODS> parts = carvedBodyParts(S);
    for (int lod = 0; lod < m.lodCount; ++lod)
        for (int slot = 0; slot < SLOT_COUNT; ++slot) {
            const bool tail = S.rat() && slot == FLESH;
            const bool hullShowsIt = lod == CHARACTER_LODS - 1 && !tail;
            MeshData& part = parts[size_t(lod)].slots[size_t(slot)];
            if (part.indices.empty() || hullShowsIt) continue;
            if (!tail && !garments[0].empty()) cullOccludedSkin(meshesOf(garments[0]), part);
            if (!tail) dropInsideClothes(S, part);
            appendMesh(m.lods[size_t(lod)].slots[size_t(slot)], std::move(part));
        }
}

void bindLivingFace(const Sculptor& S, CharacterModel& m) {
    if (S.carvedHead) {
        m.face = carvedFaceRig(S);
        return;
    }
    m.face = faceRigOf(*S.mh, S.r.head);
    const int firstFaceBone = int(S.B.size());
    const bool bearded = S.look.facialHair() != FacialHair::None;
    for (int lod = 0; lod < std::min(m.lodCount, CHARACTER_LODS - 1); ++lod) {
        auto& slots = m.lods[size_t(lod)].slots;
        bindFace(m.face, FacePart::Skin, firstFaceBone, slots[SKIN]);
        bindFace(m.face, FacePart::Eyes, firstFaceBone, slots[EYES]);
        bindFace(m.face, FacePart::Lashes, firstFaceBone, slots[LASH]);
        if (bearded) bindFace(m.face, FacePart::Beard, firstFaceBone, slots[HAIR]);
    }
}

}  // namespace

CharacterModel buildCharacter(const Appearance& a, const BuildOptions& opts) {
    constexpr int PROXY_LOD = CHARACTER_LODS - 1;
    CharacterModel m;
    m.lodCount = std::clamp(opts.lods, 1, CharacterModel::LODS);
    Sculptor S(a);
    for (int lod = 0; lod < CHARACTER_LODS; ++lod) S.weaponTriangles[size_t(lod)] = opts.policy.weaponTriangles(lod);
    const char* glbPath = opts.authoredOutfits ? heroGlbPath(a) : nullptr;
    bool glbLoaded = false;
    if (glbPath && !resolveAssetPath(glbPath).empty()) {
        S.buildBody();
        S.skin();
        sculpt::attachWeapons(S);
        for (Layer& L : S.layers) L.finish();
        glbLoaded = appendHeroGlbOutfit(S, glbPath, m);
    }
    if (!glbLoaded) {
        S.layers.clear();
        S.rigid.clear();
        S.vents.clear();
        S.modelled.clear();
        S.body.clear();
        sculpt::sculptCharacter(S);
    }

    std::vector<LayerMeshes> parts(S.layers.size());
    auto work = [&](int begin, int end) {
        for (int i = begin; i < end; ++i) meshLayer(S, size_t(i), m.lodCount, parts[size_t(i)]);
    };
    const int n = int(S.layers.size());
    if (opts.jobs) opts.jobs->parallelFor(n, 1, work);
    else work(0, n);
    const std::optional<DirectionalDepth> faceMask = maskOnTheFace(S, parts);
    for (size_t i = 0; i < parts.size(); ++i)
        for (int lod = 0; lod < m.lodCount; ++lod) appendMesh(m.lods[size_t(lod)].slots[size_t(S.layers[i].slot)], std::move(parts[i][size_t(lod)]));
    GarmentLods garments = fitGarments(S, m.lodCount);
    for (auto& level : garments)
        for (auto& piece : level) deepenHeadgear(S, piece.second);
    if (S.mh) {
        const MeshData* parts3[3] = {&S.mh->body, &S.mh->eyes, &S.mh->lashes};
        const int slots[3] = {SKIN, EYES, LASH};
        for (int k = 0; k < 3; ++k) {
            if (parts3[k]->indices.empty() || (S.carvedHead && slots[k] != SKIN)) continue;
            MeshData src = *parts3[k];
            if (slots[k] == SKIN) beardShadow(*S.mh, S.look.facialHair(), S.r.head, src);
            if (slots[k] == SKIN) paintFaceBlend(*S.mh, faceBlendOf(S.look), src);
            if (slots[k] == SKIN && S.rat()) bareHandsAndFeet(S, src);
            MeshData fitted = fitMakeHumanMesh(S, src);
            if (S.carvedHead) cutOwnHead(S, fitted);
            if (glbLoaded && slots[k] == SKIN) cullOccludedSkin(nearOutfit(m), fitted);
            if (slots[k] == SKIN && !garments[0].empty()) cullOccludedSkin(meshesOf(garments[0]), fitted, GARMENT_COVER_DISTANCE, -1e9f, S.P(S.r.neck, {0, 0, 0}).y);
            if (slots[k] == SKIN && !glbLoaded) {
                cullSkinUnderModelledHeadwear(S, fitted);
                if (S.human()) hairShadow(S, fitted);
                bakeSkinContactAO(S, meshesOf(garments[0]), fitted);
            }
            if (S.carvedBody && S.automaton()) fitted = underPlates(fitted, S.r);
            const int shownIn = S.carvedBody && S.automaton() ? int(FLESH) : slots[k];
            static constexpr float HEAD_ERR[CharacterModel::LODS] = {0.0005f, 0.0018f, 0.0045f};
            static constexpr float DETAIL_ERR[CharacterModel::LODS] = {0.0f, 0.0012f, 0.0045f};
            static constexpr float BODY_ERR[CharacterModel::LODS] = {0.0012f, 0.0035f, 0.008f};
            const std::vector<MeshData> skinParts = splitSkin(S, fitted, slots[k] == SKIN && !glbLoaded);
            for (int lod = 0; lod < m.lodCount; ++lod) {
                const bool lashesInvisibleInCrowd = slots[k] == LASH && lod == 2;
                if (lashesInvisibleInCrowd) continue;
                MeshData& dst = m.lods[size_t(lod)].slots[size_t(shownIn)];
                if (glbLoaded && lod == 2) {
                    if (slots[k] == SKIN) {
                        appendMesh(dst, simplifyWeldedLod(skinParts[SKIN_HEAD], 0.06f, 160));
                        appendMesh(dst, simplifyWeldedLod(skinParts[SKIN_BODY], 0.08f, 100));
                    } else if (slots[k] == EYES) {
                        appendMesh(dst, simplifyWeldedLod(fitted, 0.05f, 24));
                    }
                } else if (slots[k] == SKIN && lod == 0 && !glbLoaded) {
                    for (const MeshData& part : skinParts) appendMesh(dst, roundedAlongNormals(part));
                } else {
                    appendMesh(dst, simplifyMakeHuman(skinParts[SKIN_HEAD], HEAD_ERR[lod]));
                    appendMesh(dst, lod < PROXY_LOD ? MeshData(skinParts[SKIN_UNDERWEAR_EDGE]) : simplifyMakeHuman(skinParts[SKIN_UNDERWEAR_EDGE], DETAIL_ERR[lod]));
                    appendMesh(dst, simplifyMakeHuman(skinParts[SKIN_BODY], BODY_ERR[lod]));
                }
            }
        }
    }
    for (int lod = 0; lod < std::min(m.lodCount, PROXY_LOD); ++lod) appendGarments(garments[size_t(lod)], m.lods[size_t(lod)]);
    static constexpr float MODELLED_ERR[CharacterModel::LODS] = {0.0008f, 0.004f, 0.009f};
    std::array<MeshData, SLOT_COUNT> farHeadgear;
    const std::optional<WornHeadgear> headgear = coveringHeadgear(S);
    if (headgear && headgear->closed)
        for (int lod = 0; lod < m.lodCount; ++lod) hideNapeUnder(headgear->cover, m.lods[size_t(lod)].slots[SKIN]);
    const HeadCover headCover{headgear ? &headgear->cover : nullptr, faceMask ? &*faceMask : nullptr, headgear && headgear->closed};
    for (const Sculptor::Modelled& part : S.modelled)
        for (int lod = 0; lod < m.lodCount; ++lod) {
            const bool besideProxy = lod == CHARACTER_LODS - 1 && proxyCovers(part.slot);
            if (besideProxy && !staysOnTheHead(S, part)) continue;
            static constexpr float MODELLED_MIN_PART[CharacterModel::LODS] = {0.004f, 0.015f, 0.045f};
            mm::hs::Soup soup = authoredModelledLod(part, lod);
            if (!part.handMade()) {
                if (lod > 0) mm::hs::dropSmall(soup, MODELLED_MIN_PART[lod]);
                mm::hs::simplify(soup, MODELLED_ERR[lod]);
            }
            if (soup.idx.empty()) continue;
            const bool hairStrips = part.slot == HAIR && !soup.uv.empty();
            MeshData md = hairStrips ? mm::hs::stripMesh(soup) : mm::hs::toMesh(soup, part.crease);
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
            const bool keepsItsShape = headgear && headgear->closed && part.equip == EQ_HEAD;
            if (!keepsItsShape) deepenHeadgear(S, md);
            if (headgear && part.equip == EQ_HEAD) headgear->fit.apply(md);
            const Vec3 headC = S.P(S.r.head, {0.0f, 0.123f, -0.016f});
            for (MeshVertex& v : md.vertices) {
                v.g = pieceTag(part.equip);
                if (part.slot == HAIR) {
                    const Vec3 d = Vec3{v.px, v.py, v.pz} - headC;
                    v.normal = packNormal(combedNormal(unpackNormal10(v.normal), d, hairStrips ? STRIP_VOLUME_SHARE : HAIR_VOLUME_SHARE));
                    if (hairStrips && v.v >= 0.0f) {
                        v.r = HAIR_STRIP_MARK;
                        continue;
                    }
                    v.ao = uint8_t(std::lround(255.0f - (255.0f - float(v.ao)) * HAIR_LOCK_OCCLUSION));
                    v.u = std::atan2(d.x, d.z) * (1.8f / mm::PI);
                    v.v = 1.2f - d.y * 6.0f + d.z * 1.2f;
                }
                const float ground = 0.82f + 0.18f * std::clamp((v.py - 0.12f) / 1.35f, 0.0f, 1.0f);
                v.ao = uint8_t(std::clamp(std::lround(float(v.ao) * ground), 48l, 255l));
            }
            appendMesh(besideProxy ? farHeadgear[size_t(part.slot)] : m.lods[size_t(lod)].slots[size_t(part.slot)], std::move(md));
        }
    m.rigid = std::move(S.rigid);
    if (S.carvedBody && !glbLoaded) appendCarvedBody(S, garments, m);
    if (S.carvedHead) {
        if (!S.mh)
            for (int lod = 0; lod < std::min(m.lodCount, PROXY_LOD); ++lod) cutOwnHead(S, m.lods[size_t(lod)].slots[SKIN]);
        appendCarvedHead(S, m, 0, PROXY_LOD - 1, headCover);
    }
    if (m.lodCount == CHARACTER_LODS && !glbLoaded) {
        size_t kept = 0, weapons2 = 0;
        for (int s = 0; s < SLOT_COUNT; ++s)
            if (!proxyCovers(s)) kept += m.lods[PROXY_LOD].slots[size_t(s)].indices.size() / 3;
        for (const RigidPart& p : m.rigid) weapons2 += p.lods[PROXY_LOD].indices.size() / 3;
        const size_t totalBudget = opts.policy.triangles[PROXY_LOD];
        const size_t body = totalBudget > weapons2 + kept + 64 ? totalBudget - weapons2 : opts.policy.bodyTriangles(PROXY_LOD);
        buildProxy(S, m.lods[PROXY_LOD - 1], m.lods[PROXY_LOD], body > kept + 64 ? body - kept : 64);
    }
    if (S.carvedHead && m.lodCount > PROXY_LOD) {
        cutOwnHead(S, m.lods[PROXY_LOD].slots[SKIN]);
        appendCarvedHead(S, m, PROXY_LOD, PROXY_LOD, headCover);
        for (size_t slot = 0; slot < farHeadgear.size(); ++slot)
            if (!farHeadgear[slot].indices.empty()) appendMesh(m.lods[PROXY_LOD].slots[slot], std::move(farHeadgear[slot]));
    }
    if (m.lodCount > PROXY_LOD) appendGarments(garments[PROXY_LOD], m.lods[PROXY_LOD]);
    static constexpr float BUDGET_ERROR[CharacterModel::LODS] = {0.002f, 0.008f, 0.016f};
    static constexpr float GLB_BUDGET_ERROR[CharacterModel::LODS] = {0.002f, 0.008f, 0.06f};
    for (int lod = 0; lod < m.lodCount; ++lod) {
        size_t weapons = 0;
        for (const RigidPart& p : m.rigid) weapons += p.lods[size_t(lod)].indices.size() / 3;
        const size_t budget = opts.policy.triangles[size_t(lod)];
        const size_t targetBody = budget > weapons ? std::max<size_t>(budget - weapons, opts.policy.bodyTriangles(lod) / 2) : opts.policy.bodyTriangles(lod) / 2;
        if (glbLoaded && lod == 2) {
            size_t curOutfit = 0, exempt = 0;
            for (int s = 0; s < SLOT_COUNT; ++s) {
                const size_t tr = m.lods[2].slots[size_t(s)].indices.size() / 3;
                if (budgetExempt(s)) exempt += tr;
                else curOutfit += tr;
            }
            const size_t outfitTarget = targetBody > exempt ? targetBody - exempt : targetBody / 4;
            if (curOutfit > outfitTarget && curOutfit > 0) {
                for (int s = 0; s < SLOT_COUNT; ++s) {
                    MeshData& slot = m.lods[2].slots[size_t(s)];
                    const size_t tr = slot.indices.size() / 3;
                    if (tr == 0 || budgetExempt(s)) continue;
                    const size_t share = std::max<size_t>(16, size_t(double(outfitTarget) * double(tr) / double(curOutfit)));
                    if (share < tr) slot = simplifyWeldedLod(slot, 0.25f, share);
                }
            }
        }
        fitTriangleBudget(m.lods[size_t(lod)], targetBody, glbLoaded ? GLB_BUDGET_ERROR[lod] : BUDGET_ERROR[lod]);
    }
    m.vents = std::move(S.vents);
    m.skel = S.mh ? S.mh->skel : S.r.skel;
    for (const Mat4& b : S.B) m.inverseBind.push_back(b.inverse());
    if (S.mh || S.carvedHead) bindLivingFace(S, m);
    return m;
}

}  // namespace game
