#include "game/content/characters.hpp"
#include "game/content/humanbeard.hpp"

#include <algorithm>
#include <cmath>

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

/** A level of detail of a MakeHuman mesh: unused vertices dropped, edges collapsed within `maxError` metres.
 * UV seams are open boundaries in the split render mesh and stay put; vertices keep their attributes. */
MeshData simplifyMakeHuman(const MeshData& md, float maxError) {
    std::vector<Vec3> pos;
    pos.reserve(md.vertices.size());
    for (const MeshVertex& v : md.vertices) pos.push_back({v.px, v.py, v.pz});
    std::vector<uint32_t> idx = md.indices, origin;
    simplifyMesh(pos, idx, maxError, 0, &origin);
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
        static constexpr float MAX_ERR[CharacterModel::LODS] = {0.0005f, 0.0025f, 0.008f}, CELL_ERR[CharacterModel::LODS] = {0.06f, 0.35f, 1.0f};
        const float hard = L.hard ? (lod == 0 ? 2.5f : 2.0f) : 1.0f;
        simplifyMesh(pos, idx, std::min(MAX_ERR[lod], L.cell * CELL_ERR[lod]) * hard);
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
            sl(SL_BUILD, 0.12f), sl(SL_MUSCLE, 0.6f), sl(SL_WEIGHT, 0.22f), sl(SL_HEIGHT, 0.6f), sl(SL_AGE, 0.45f), sl(SL_JAW, 0.62f), sl(SL_FACE_LENGTH, 0.58f);
            st(SC::Hair, int(Hair::Cropped));
            wear({IT_WIDE_HAT, IT_DUSTER, IT_LEATHER_TROUSERS, IT_BUCKLE_BOOTS, IT_BOILER, IT_RIFLE});
            col(C_SKIN, 3), col(C_HAIR, 1), col(C_EYES, 4), col(C_CLOTH, 10), col(C_CLOTH2, 12), col(C_LEATHER, 1), col(C_METAL, 3), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Gunslinger:  // Schuetzin: wide hat, short open duster over a bustier, bare midriff, thigh boots, steam rifle
            p.species = Species::Human;
            sl(SL_BUILD, 0.88f), sl(SL_MUSCLE, 0.6f), sl(SL_WEIGHT, 0.1f), sl(SL_HEIGHT, 0.55f), sl(SL_AGE, 0.35f), sl(SL_CHEEKBONES, 0.68f);
            sl(SL_LASHES, 0.75f), sl(SL_WAIST, 0.35f), sl(SL_HIPS, 0.55f), sl(SL_LIP_UPPER, 0.55f);
            col(C_LIPS, 3);
            st(SC::Hair, int(Hair::Topknot));
            wear({IT_WIDE_HAT, IT_SHORT_DUSTER, IT_LEATHER_LEGGINGS, IT_HIGH_BOOTS, IT_BOILER, IT_RIFLE});
            col(C_SKIN, 2), col(C_HAIR, 1), col(C_EYES, 4), col(C_CLOTH, 10), col(C_CLOTH2, 12), col(C_LEATHER, 1), col(C_METAL, 3), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Vanguard:  // Bollwerk: massive plate with a horn, layered pauldrons, domed helm, tower shield, curved sabre
            p.species = Species::Human;
            sl(SL_BUILD, 0.1f), sl(SL_MUSCLE, 0.85f), sl(SL_WEIGHT, 0.59f), sl(SL_HEIGHT, 1.0f), sl(SL_SHOULDERS, 1.0f), sl(SL_JAW, 0.7f);
            st(SC::Hair, int(Hair::Cropped));  // no beard: the helm is closed
            wear({IT_DOME_HELM, IT_PLATED_HORN, IT_GREAVES, IT_PLATE_BOOTS, IT_PAULDRONS, IT_HAMMER, IT_TOWER_SHIELD});
            col(C_SKIN, 2), col(C_HAIR, 2), col(C_EYES, 1), col(C_CLOTH, 12), col(C_CLOTH2, 11), col(C_LEATHER, 1), col(C_METAL, 0), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Shieldmaiden:  // Bollwerk-Kriegerin: plate bustier, bare midriff, one huge pauldron, greaves, hammer and tower shield
            p.species = Species::Human;
            sl(SL_BUILD, 0.82f), sl(SL_MUSCLE, 0.85f), sl(SL_WEIGHT, 0.2f), sl(SL_HEIGHT, 0.85f), sl(SL_SHOULDERS, 0.75f), sl(SL_AGE, 0.4f);
            sl(SL_CHEEKBONES, 0.7f), sl(SL_JAW, 0.55f), sl(SL_LASHES, 0.7f), sl(SL_WAIST, 0.4f), sl(SL_HIPS, 0.55f);
            col(C_LIPS, 3);
            st(SC::Hair, int(Hair::Topknot));
            wear({IT_PLATE_BUSTIER, IT_GREAVES, IT_PLATE_BOOTS, IT_ASYM_PAULDRONS, IT_HAMMER, IT_TOWER_SHIELD});
            col(C_SKIN, 1), col(C_HAIR, 2), col(C_EYES, 1), col(C_CLOTH, 12), col(C_CLOTH2, 11), col(C_LEATHER, 1), col(C_METAL, 0), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Mender:  // Feldscher: cream field coat with armband, red sash and medkit, goggles in the hair, lantern staff
            p.species = Species::Human;
            sl(SL_BUILD, 0.9f), sl(SL_WEIGHT, 0.08f), sl(SL_MUSCLE, 0.55f), sl(SL_HEIGHT, 0.5f), sl(SL_AGE, 0.4f), sl(SL_CHEEKBONES, 0.62f), sl(SL_LASHES, 0.75f), sl(SL_LIP_UPPER, 0.55f);
            col(C_LIPS, 1);
            st(SC::Hair, int(Hair::Bun));
            wear({IT_GOGGLES, IT_SHORT_FIELD_COAT, IT_LEATHER_LEGGINGS, IT_HIGH_BOOTS, IT_LANTERN_STAFF});
            col(C_SKIN, 1), col(C_HAIR, 3), col(C_EYES, 2), col(C_CLOTH, 14), col(C_CLOTH2, 12), col(C_LEATHER, 1), col(C_METAL, 3), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Surgeon:  // Feldscher: long ivory field coat with red cross, brass pauldrons, boiler pack, lantern staff
            p.species = Species::Human;
            sl(SL_BUILD, 0.1f), sl(SL_MUSCLE, 0.7f), sl(SL_WEIGHT, 0.3f), sl(SL_HEIGHT, 0.7f), sl(SL_SHOULDERS, 0.7f), sl(SL_AGE, 0.45f), sl(SL_JAW, 0.66f);
            st(SC::Hair, int(Hair::SweptBack));
            st(SC::FacialHair, int(FacialHair::FullBeard));
            wear({IT_FIELD_COAT, IT_LEATHER_TROUSERS, IT_BUCKLE_BOOTS, IT_PAULDRONS, IT_BOILER, IT_LANTERN_STAFF});
            col(C_SKIN, 3), col(C_HAIR, 0), col(C_EYES, 2), col(C_CLOTH, 14), col(C_CLOTH2, 12), col(C_LEATHER, 1), col(C_METAL, 3), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Striker:  // Klinge: fitted leather armour, riveted shoulder plates and vambraces, red neckerchief and sash, two cleavers
            p.species = Species::Human;
            sl(SL_BUILD, 0.85f), sl(SL_MUSCLE, 0.68f), sl(SL_WEIGHT, 0.05f), sl(SL_HEIGHT, 0.55f), sl(SL_CHEEKBONES, 0.7f), sl(SL_EYE_TILT, 0.6f);
            sl(SL_LASHES, 0.7f), sl(SL_WAIST, 0.4f);
            col(C_LIPS, 3);
            st(SC::Hair, int(Hair::Topknot));
            wear({IT_LEATHER_BUSTIER, IT_ASYM_PAULDRONS, IT_LEATHER_LEGGINGS, IT_SPLINT_BOOTS, IT_CLEAVER, IT_OFF_CLEAVER});
            col(C_SKIN, 2), col(C_HAIR, 0), col(C_EYES, 4), col(C_CLOTH, 1), col(C_CLOTH2, 12), col(C_LEATHER, 1), col(C_METAL, 3), col(C_TRIM, 0),
                col(C_GLOW, GLOW_STEAM_BLUE);
            break;
        case Archetype::Reaver:  // Klinge-Kaempfer: dark leather cuirass, big pauldrons, red scarf and sash, two steam cleavers
            p.species = Species::Human;
            sl(SL_BUILD, 0.08f), sl(SL_MUSCLE, 0.8f), sl(SL_WEIGHT, 0.2f), sl(SL_HEIGHT, 0.7f), sl(SL_SHOULDERS, 0.8f), sl(SL_AGE, 0.35f), sl(SL_JAW, 0.7f);
            st(SC::Hair, int(Hair::Cropped));
            st(SC::FacialHair, int(FacialHair::Goatee));
            wear({IT_LEATHER_ARMOUR, IT_PAULDRONS, IT_LEATHER_LEGGINGS, IT_SPLINT_BOOTS, IT_CLEAVER, IT_OFF_CLEAVER});
            col(C_SKIN, 3), col(C_HAIR, 0), col(C_EYES, 1), col(C_CLOTH, 1), col(C_CLOTH2, 12), col(C_LEATHER, 1), col(C_METAL, 0), col(C_TRIM, 0),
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
            static constexpr float MAX_ERR[CharacterModel::LODS] = {0.0f, 0.003f, 0.009f};
            for (int lod = 0; lod < m.lodCount; ++lod) {
                if (slots[k] == LASH && lod == 2) continue;  // invisible at crowd distance
                appendMesh(m.lods[size_t(lod)].slots[size_t(slots[k])], simplifyMakeHuman(fitted, MAX_ERR[lod]));
            }
        }
        // hair cards (the sculptor left the hair out for these styles); simplified on one side, then doubled
        if (const int style = hairProxyStyle(S.look); style >= 0) {
            // sculpted facial hair shares the slot: its UVs (unused by its shading) must not look like a card's
            for (int lod = 0; lod < m.lodCount; ++lod)
                for (MeshVertex& v : m.lods[size_t(lod)].slots[HAIR].vertices) v.u = v.v = 0;
            const MeshData cards = fitHairCards(S, fitHairStyle(*S.mh, style));
            // LOD 0 keeps every card (fewer leave holes in the dense styles up close). Cards barely simplify
            // (their open edges stay), so the far LODs keep fewer whole cards instead: the
            // outermost by the style's own occlusion (not the outfit's: a collar must not make the hair go
            // first). One side per card; near LODs are doubled, the far one faces outwards only.
            static constexpr size_t HAIR_TRIS[CharacterModel::LODS] = {9000, 900, 650};
            static constexpr float HAIR_ERR[CharacterModel::LODS] = {0.0f, 0.004f, 0.012f};
            for (int lod = 0; lod < m.lodCount && !cards.indices.empty(); ++lod) {
                MeshData l = simplifyMakeHuman(reduceHairCards(cards, HAIR_TRIS[lod], lod == 2), HAIR_ERR[lod]);
                if (lod < 2) addHairBackFaces(l);
                appendMesh(m.lods[size_t(lod)].slots[HAIR], std::move(l));
            }
        }
    }
    // procedural beard cards on MakeHuman faces (the sculptor leaves their facial hair out)
    if (S.mh && S.look.facialHair() != FacialHair::None) {
        const MeshData beard = beardCards(*S.mh, S.look.facialHair(), S.seed, S.r.head);
        static constexpr int EVERY[CharacterModel::LODS] = {1, 2, 10};
        for (int lod = 0; lod < m.lodCount && !beard.indices.empty(); ++lod) {
            MeshData l = fitHairCards(S, everyNthBeardCard(beard, EVERY[lod]));
            addHairBackFaces(l);
            appendMesh(m.lods[size_t(lod)].slots[HAIR], std::move(l));
        }
    }
    // hand-modelled armour: simplified per LOD (like the sculpted layers), skinned 100 % to its bone
    static constexpr float MODELLED_ERR[CharacterModel::LODS] = {0.0005f, 0.0025f, 0.012f};
    for (const Sculptor::Modelled& part : S.modelled)
        for (int lod = 0; lod < m.lodCount; ++lod) {
            static constexpr float MODELLED_MIN_PART[CharacterModel::LODS] = {0.0f, 0.022f, 0.06f};  // rivets, then bosses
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
    m.vents = std::move(S.vents);
    m.skel = S.mh ? S.mh->skel : S.r.skel;
    for (const Mat4& b : S.B) m.inverseBind.push_back(b.inverse());
    return m;
}

}  // namespace game
